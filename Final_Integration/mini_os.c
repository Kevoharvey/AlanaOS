#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define TASK_COUNT 10
#define QUEUE_CAPACITY 10
#define WORKER_PROCESS_COUNT 2
#define THREADS_PER_PROCESS 3
#define TOTAL_THREAD_COUNT (WORKER_PROCESS_COUNT * THREADS_PER_PROCESS)
#define TASK_NAME_LENGTH 32
#define EXEC_FAILURE_STATUS 127

typedef enum {
    TASK_PENDING,
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED
} TaskStatus;

typedef enum {
    PROCESS_PENDING,
    PROCESS_RUNNING,
    PROCESS_COMPLETED,
    PROCESS_FAILED,
    PROCESS_TERMINATED
} ProcessStatus;

typedef struct {
    int task_id;
    int data;
    TaskStatus status;
    char name[TASK_NAME_LENGTH];
} Task;

typedef struct {
    Task tasks[QUEUE_CAPACITY];
    int front;
    int rear;
    int count;
} TaskQueue;

typedef struct {
    pthread_mutex_t mutex;
    TaskQueue queue;
    TaskStatus task_status[TASK_COUNT];
    int completed_count;
    int next_thread_id;
    int threads_created;
    int threads_joined;
    int shutdown;
} SharedState;

typedef struct {
    int task_id;
    pid_t worker_pid;
    int thread_id;
    long long result;
    int completion_status;
} ResultMessage;

typedef struct {
    int worker_id;
    pid_t pid;
    pid_t parent_pid;
    ProcessStatus status;
    int exit_code;
    int termination_signal;
    int collected;
} ProcessInfo;

typedef struct {
    SharedState *shared;
    int result_fd;
    pthread_mutex_t result_mutex;
} ProcessContext;

typedef struct {
    ProcessContext *process;
    int thread_id;
    int failed;
} ThreadContext;

static sem_t *available_tasks = SEM_FAILED;
static sem_t *available_slots = SEM_FAILED;

static void report_pthread_error(const char *operation, int error)
{
    fprintf(stderr, "%s: %s\n", operation, strerror(error));
}

static int close_fd(int *fd, const char *description)
{
    if (*fd < 0) {
        return 0;
    }

    int value = *fd;
    *fd = -1;
    if (close(value) == -1) {
        perror(description);
        return -1;
    }
    return 0;
}

static int lock_shared(SharedState *shared)
{
    int error = pthread_mutex_lock(&shared->mutex);
    if (error != 0) {
        report_pthread_error("pthread_mutex_lock", error);
        return -1;
    }
    return 0;
}

static int unlock_shared(SharedState *shared)
{
    int error = pthread_mutex_unlock(&shared->mutex);
    if (error != 0) {
        report_pthread_error("pthread_mutex_unlock", error);
        return -1;
    }
    return 0;
}

static int wait_semaphore(sem_t *semaphore, const char *description)
{
    while (sem_wait(semaphore) == -1) {
        if (errno == EINTR) {
            continue;
        }
        perror(description);
        return -1;
    }
    return 0;
}

static int post_semaphore(sem_t *semaphore, const char *description)
{
    if (sem_post(semaphore) == -1) {
        perror(description);
        return -1;
    }
    return 0;
}

static int semaphore_name(char *name, size_t size, const char *shared_name,
                          const char *suffix)
{
    int length = snprintf(name, size, "%s_%s", shared_name, suffix);
    if (length < 0 || (size_t)length >= size) {
        fprintf(stderr, "Semaphore name is too long.\n");
        return -1;
    }
    return 0;
}

static void close_semaphores(void)
{
    if (available_tasks != SEM_FAILED && sem_close(available_tasks) == -1) {
        perror("sem_close available_tasks");
    }
    if (available_slots != SEM_FAILED && sem_close(available_slots) == -1) {
        perror("sem_close available_slots");
    }
    available_tasks = SEM_FAILED;
    available_slots = SEM_FAILED;
}

static int unlink_semaphores(const char *shared_name)
{
    char tasks_name[32];
    char slots_name[32];
    int failed = 0;
    if (semaphore_name(tasks_name, sizeof(tasks_name), shared_name, "t") == -1 ||
        semaphore_name(slots_name, sizeof(slots_name), shared_name, "s") == -1) {
        return -1;
    }
    if (sem_unlink(tasks_name) == -1 && errno != ENOENT) {
        perror("sem_unlink available_tasks");
        failed = 1;
    }
    if (sem_unlink(slots_name) == -1 && errno != ENOENT) {
        perror("sem_unlink available_slots");
        failed = 1;
    }
    return failed ? -1 : 0;
}

static int open_semaphores(const char *shared_name, int create)
{
    char tasks_name[32];
    char slots_name[32];
    if (semaphore_name(tasks_name, sizeof(tasks_name), shared_name, "t") == -1 ||
        semaphore_name(slots_name, sizeof(slots_name), shared_name, "s") == -1) {
        return -1;
    }

    if (create) {
        available_tasks = sem_open(tasks_name, O_CREAT | O_EXCL, 0600, 0);
    } else {
        available_tasks = sem_open(tasks_name, 0);
    }
    if (available_tasks == SEM_FAILED) {
        perror("sem_open available_tasks");
        return -1;
    }

    if (create) {
        available_slots = sem_open(slots_name, O_CREAT | O_EXCL, 0600,
                                   QUEUE_CAPACITY);
    } else {
        available_slots = sem_open(slots_name, 0);
    }
    if (available_slots == SEM_FAILED) {
        perror("sem_open available_slots");
        close_semaphores();
        if (create) {
            unlink_semaphores(shared_name);
        }
        return -1;
    }
    return 0;
}

static int enqueue(TaskQueue *queue, const Task *task)
{
    if (queue->count == QUEUE_CAPACITY) {
        return 0;
    }
    queue->tasks[queue->rear] = *task;
    queue->rear = (queue->rear + 1) % QUEUE_CAPACITY;
    ++queue->count;
    return 1;
}

static int dequeue(TaskQueue *queue, Task *task)
{
    if (queue->count == 0) {
        return 0;
    }
    *task = queue->tasks[queue->front];
    queue->front = (queue->front + 1) % QUEUE_CAPACITY;
    --queue->count;
    return 1;
}

static int write_full(int fd, const void *buffer, size_t size)
{
    const unsigned char *bytes = buffer;
    size_t written = 0;

    while (written < size) {
        ssize_t count = write(fd, bytes + written, size - written);
        if (count > 0) {
            written += (size_t)count;
        } else if (count == -1 && errno == EINTR) {
            continue;
        } else {
            if (count == 0) {
                errno = EIO;
            }
            perror("write result pipe");
            return -1;
        }
    }
    return 0;
}

/* Returns 1 for one full message, 0 for EOF, or -1 for an error. */
static int read_result(int fd, ResultMessage *message)
{
    unsigned char *bytes = (unsigned char *)message;
    size_t received = 0;

    while (received < sizeof(*message)) {
        ssize_t count = read(fd, bytes + received,
                             sizeof(*message) - received);
        if (count > 0) {
            received += (size_t)count;
        } else if (count == -1 && errno == EINTR) {
            continue;
        } else if (count == 0 && received == 0) {
            return 0;
        } else if (count == 0) {
            fprintf(stderr, "Incomplete result message at pipe EOF.\n");
            return -1;
        } else {
            perror("read result pipe");
            return -1;
        }
    }
    return 1;
}

static int initialize_shared_state(SharedState *shared)
{
    memset(shared, 0, sizeof(*shared));

    pthread_mutexattr_t mutex_attributes;
    int error = pthread_mutexattr_init(&mutex_attributes);
    if (error != 0) {
        report_pthread_error("pthread_mutexattr_init", error);
        return -1;
    }
    error = pthread_mutexattr_setpshared(&mutex_attributes,
                                         PTHREAD_PROCESS_SHARED);
    if (error != 0) {
        report_pthread_error("pthread_mutexattr_setpshared", error);
        pthread_mutexattr_destroy(&mutex_attributes);
        return -1;
    }
    error = pthread_mutex_init(&shared->mutex, &mutex_attributes);
    pthread_mutexattr_destroy(&mutex_attributes);
    if (error != 0) {
        report_pthread_error("pthread_mutex_init", error);
        return -1;
    }

    shared->queue.front = 0;
    shared->queue.rear = 0;
    shared->queue.count = 0;
    for (int index = 0; index < TASK_COUNT; ++index) {
        shared->task_status[index] = TASK_PENDING;
    }
    return 0;
}

static int destroy_shared_state(SharedState *shared)
{
    int failed = 0;
    int error = pthread_mutex_destroy(&shared->mutex);
    if (error != 0) {
        report_pthread_error("pthread_mutex_destroy", error);
        failed = 1;
    }
    return failed ? -1 : 0;
}

static int calculate_task(const Task *task, long long *result)
{
    if (task->task_id < 1 || task->task_id > TASK_COUNT ||
        task->data < 0 || result == NULL) {
        return 0;
    }

    /* Add the input to itself input times to calculate its square. */
    *result = 0;
    for (int count = 0; count < task->data; ++count) {
        *result += task->data;
    }
    return 1;
}

static int send_result(ProcessContext *process,
                       const ResultMessage *message)
{
    int error = pthread_mutex_lock(&process->result_mutex);
    if (error != 0) {
        report_pthread_error("pthread_mutex_lock result pipe", error);
        return -1;
    }

    int failed = write_full(process->result_fd, message, sizeof(*message));
    error = pthread_mutex_unlock(&process->result_mutex);
    if (error != 0) {
        report_pthread_error("pthread_mutex_unlock result pipe", error);
        failed = 1;
    }
    return failed ? -1 : 0;
}

static void *worker_thread(void *argument)
{
    ThreadContext *worker = argument;
    SharedState *shared = worker->process->shared;

    if (lock_shared(shared) == -1) {
        worker->failed = 1;
        return NULL;
    }
    worker->thread_id = ++shared->next_thread_id;
    if (unlock_shared(shared) == -1) {
        worker->failed = 1;
        return NULL;
    }
    printf("[Worker thread %d | PID %ld] Started.\n",
           worker->thread_id, (long)getpid());

    for (;;) {
        if (wait_semaphore(available_tasks,
                           "sem_wait available_tasks") == -1) {
            worker->failed = 1;
            return NULL;
        }
        if (lock_shared(shared) == -1) {
            worker->failed = 1;
            return NULL;
        }

        Task task;
        if (!dequeue(&shared->queue, &task)) {
            int should_exit = shared->shutdown;
            if (unlock_shared(shared) == -1) {
                worker->failed = 1;
                return NULL;
            }
            if (should_exit) {
                break;
            }
            continue;
        }

        int task_valid = task.task_id >= 1 && task.task_id <= TASK_COUNT &&
                         shared->task_status[task.task_id - 1] == TASK_PENDING;
        if (task_valid) {
            shared->task_status[task.task_id - 1] = TASK_RUNNING;
            task.status = TASK_RUNNING;
        }
        if (unlock_shared(shared) == -1) {
            worker->failed = 1;
            return NULL;
        }
        if (post_semaphore(available_slots,
                           "sem_post available_slots") == -1) {
            worker->failed = 1;
        }

        printf("[Worker thread %d | PID %ld] Processing task %d.\n",
               worker->thread_id, (long)getpid(), task.task_id);
        long long result = 0;
        int success = task_valid && calculate_task(&task, &result);

        if (lock_shared(shared) == -1) {
            worker->failed = 1;
            return NULL;
        }
        if (success && shared->task_status[task.task_id - 1] == TASK_RUNNING) {
            shared->task_status[task.task_id - 1] = TASK_COMPLETED;
            ++shared->completed_count;
            task.status = TASK_COMPLETED;
        } else {
            success = 0;
            if (task.task_id >= 1 && task.task_id <= TASK_COUNT) {
                shared->task_status[task.task_id - 1] = TASK_FAILED;
            }
            task.status = TASK_FAILED;
        }
        if (unlock_shared(shared) == -1) {
            worker->failed = 1;
            return NULL;
        }

        ResultMessage message = {
            .task_id = task.task_id,
            .worker_pid = getpid(),
            .thread_id = worker->thread_id,
            .result = result,
            .completion_status = success
        };
        if (send_result(worker->process, &message) == -1) {
            worker->failed = 1;
        }
    }

    printf("[Worker thread %d | PID %ld] Exiting.\n",
           worker->thread_id, (long)getpid());
    return NULL;
}

static int parse_long(const char *text, long minimum, long maximum, long *value)
{
    char *end = NULL;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        parsed < minimum || parsed > maximum) {
        return -1;
    }
    *value = parsed;
    return 0;
}

static int run_worker_mode(int argc, char *argv[])
{
    if (argc != 6) {
        fprintf(stderr, "Invalid worker arguments.\n");
        return EXIT_FAILURE;
    }

    long worker_index_long;
    long result_fd_long;
    long expected_pid_long;
    if (parse_long(argv[3], 0, WORKER_PROCESS_COUNT - 1,
                   &worker_index_long) == -1 ||
        parse_long(argv[4], 0, INT_MAX, &result_fd_long) == -1 ||
        parse_long(argv[5], 1, LONG_MAX, &expected_pid_long) == -1) {
        fprintf(stderr, "Invalid worker process arguments.\n");
        return EXIT_FAILURE;
    }
    int worker_index = (int)worker_index_long;
    int result_fd = (int)result_fd_long;

    pid_t current_pid = getpid();
    if ((long)current_pid != expected_pid_long) {
        fprintf(stderr, "Worker PID changed across execvp().\n");
        close(result_fd);
        return EXIT_FAILURE;
    }
    printf("[Worker process %d] PID %ld, PPID %ld; PID preserved across execvp().\n",
           worker_index + 1, (long)current_pid, (long)getppid());

    int shared_fd = shm_open(argv[2], O_RDWR, 0);
    if (shared_fd == -1) {
        perror("worker shm_open");
        close(result_fd);
        return EXIT_FAILURE;
    }
    SharedState *shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE,
                               MAP_SHARED, shared_fd, 0);
    if (shared == MAP_FAILED) {
        perror("worker mmap");
        close(shared_fd);
        close(result_fd);
        return EXIT_FAILURE;
    }

    int failed = 0;
    if (close(shared_fd) == -1) {
        perror("worker close shared memory descriptor");
        failed = 1;
    }
    if (open_semaphores(argv[2], 0) == -1) {
        close(result_fd);
        munmap(shared, sizeof(*shared));
        return EXIT_FAILURE;
    }

    ProcessContext process = {
        .shared = shared,
        .result_fd = result_fd
    };
    int error = pthread_mutex_init(&process.result_mutex, NULL);
    if (error != 0) {
        report_pthread_error("worker result mutex init", error);
        close_semaphores();
        close(result_fd);
        munmap(shared, sizeof(*shared));
        return EXIT_FAILURE;
    }

    pthread_t threads[THREADS_PER_PROCESS];
    ThreadContext workers[THREADS_PER_PROCESS];
    int created[THREADS_PER_PROCESS] = {0};
    for (int index = 0; index < THREADS_PER_PROCESS; ++index) {
        workers[index].process = &process;
        workers[index].thread_id = 0;
        workers[index].failed = 0;
        error = pthread_create(&threads[index], NULL, worker_thread,
                               &workers[index]);
        if (error != 0) {
            report_pthread_error("pthread_create", error);
            failed = 1;
            continue;
        }
        created[index] = 1;
        if (lock_shared(shared) == 0) {
            ++shared->threads_created;
            if (unlock_shared(shared) == -1) {
                failed = 1;
            }
        } else {
            failed = 1;
        }
    }

    for (int index = 0; index < THREADS_PER_PROCESS; ++index) {
        if (!created[index]) {
            continue;
        }
        error = pthread_join(threads[index], NULL);
        if (error != 0) {
            report_pthread_error("pthread_join", error);
            failed = 1;
        } else {
            if (workers[index].failed) {
                failed = 1;
            }
            if (lock_shared(shared) == 0) {
                ++shared->threads_joined;
                if (unlock_shared(shared) == -1) {
                    failed = 1;
                }
            } else {
                failed = 1;
            }
        }
    }

    error = pthread_mutex_destroy(&process.result_mutex);
    if (error != 0) {
        report_pthread_error("worker result mutex destroy", error);
        failed = 1;
    }
    if (close_fd(&process.result_fd, "worker close result pipe") == -1) {
        failed = 1;
    }
    close_semaphores();
    if (munmap(shared, sizeof(*shared)) == -1) {
        perror("worker munmap");
        failed = 1;
    }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

static int executable_path(const char *argv0, char *path, size_t path_size)
{
    ssize_t length = readlink("/proc/self/exe", path, path_size - 1);
    if (length >= 0 && (size_t)length < path_size - 1) {
        path[length] = '\0';
        return 0;
    }

    if (length == -1 && errno != ENOENT) {
        perror("readlink /proc/self/exe");
    }
    if (strlen(argv0) >= path_size) {
        fprintf(stderr, "Executable path is too long.\n");
        return -1;
    }
    strcpy(path, argv0);
    return 0;
}

static int close_child_pipe_ends(int pipes[WORKER_PROCESS_COUNT][2],
                                 int worker_index)
{
    for (int index = 0; index < WORKER_PROCESS_COUNT; ++index) {
        if (close(pipes[index][0]) == -1) {
            perror("child close result pipe read end");
            return -1;
        }
        if (index != worker_index && close(pipes[index][1]) == -1) {
            perror("child close other worker pipe");
            return -1;
        }
    }
    return 0;
}

static void exec_worker(const char *program_path, const char *shared_name,
                        int pipes[WORKER_PROCESS_COUNT][2], int worker_index,
                        pid_t child_pid)
{
    if (close_child_pipe_ends(pipes, worker_index) == -1) {
        _exit(EXIT_FAILURE);
    }

    char worker_index_text[16];
    char result_fd_text[16];
    char expected_pid_text[32];
    snprintf(worker_index_text, sizeof(worker_index_text), "%d", worker_index);
    snprintf(result_fd_text, sizeof(result_fd_text), "%d",
             pipes[worker_index][1]);
    snprintf(expected_pid_text, sizeof(expected_pid_text), "%ld",
             (long)child_pid);

    char *const worker_arguments[] = {
        (char *)program_path,
        "--worker",
        (char *)shared_name,
        worker_index_text,
        result_fd_text,
        expected_pid_text,
        NULL
    };
    printf("[Child %d] PID %ld, PPID %ld; execvp() worker mode.\n",
           worker_index + 1, (long)getpid(), (long)getppid());
    fflush(NULL);
    execvp(program_path, worker_arguments);
    perror("execvp worker mode");
    _exit(EXEC_FAILURE_STATUS);
}

static const char *process_status_name(ProcessStatus status)
{
    switch (status) {
    case PROCESS_PENDING:
        return "PENDING";
    case PROCESS_RUNNING:
        return "RUNNING";
    case PROCESS_COMPLETED:
        return "COMPLETED";
    case PROCESS_FAILED:
        return "FAILED";
    case PROCESS_TERMINATED:
        return "TERMINATED";
    }
    return "UNKNOWN";
}

static void record_process_status(ProcessInfo *process, int status)
{
    process->collected = 1;
    if (WIFEXITED(status)) {
        process->exit_code = WEXITSTATUS(status);
        process->status = process->exit_code == EXIT_SUCCESS
                              ? PROCESS_COMPLETED : PROCESS_FAILED;
    } else if (WIFSIGNALED(status)) {
        process->termination_signal = WTERMSIG(status);
        process->status = PROCESS_TERMINATED;
    } else {
        process->status = PROCESS_FAILED;
    }
}

static int close_all_pipes(int pipes[WORKER_PROCESS_COUNT][2])
{
    int failed = 0;
    for (int index = 0; index < WORKER_PROCESS_COUNT; ++index) {
        if (close_fd(&pipes[index][0], "close result pipe read end") == -1) {
            failed = 1;
        }
        if (close_fd(&pipes[index][1], "close result pipe write end") == -1) {
            failed = 1;
        }
    }
    return failed ? -1 : 0;
}

static int run_parent(const char *program_path)
{
    char shared_name[64];
    int name_length = snprintf(shared_name, sizeof(shared_name),
                               "/alanaos_final_%ld", (long)getpid());
    if (name_length < 0 || (size_t)name_length >= sizeof(shared_name)) {
        fprintf(stderr, "Could not create shared memory name.\n");
        return EXIT_FAILURE;
    }

    int shared_fd = shm_open(shared_name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (shared_fd == -1) {
        perror("shm_open");
        return EXIT_FAILURE;
    }
    if (ftruncate(shared_fd, (off_t)sizeof(SharedState)) == -1) {
        perror("ftruncate");
        close(shared_fd);
        shm_unlink(shared_name);
        return EXIT_FAILURE;
    }
    SharedState *shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE,
                               MAP_SHARED, shared_fd, 0);
    if (shared == MAP_FAILED) {
        perror("mmap");
        close(shared_fd);
        shm_unlink(shared_name);
        return EXIT_FAILURE;
    }
    int failed = 0;
    if (close(shared_fd) == -1) {
        perror("close shared memory descriptor");
        failed = 1;
    }
    if (initialize_shared_state(shared) == -1) {
        munmap(shared, sizeof(*shared));
        shm_unlink(shared_name);
        return EXIT_FAILURE;
    }
    if (open_semaphores(shared_name, 1) == -1) {
        destroy_shared_state(shared);
        munmap(shared, sizeof(*shared));
        shm_unlink(shared_name);
        return EXIT_FAILURE;
    }

    int pipes[WORKER_PROCESS_COUNT][2];
    for (int index = 0; index < WORKER_PROCESS_COUNT; ++index) {
        pipes[index][0] = -1;
        pipes[index][1] = -1;
    }
    for (int index = 0; index < WORKER_PROCESS_COUNT; ++index) {
        if (pipe(pipes[index]) == -1) {
            perror("pipe");
            close_all_pipes(pipes);
            close_semaphores();
            unlink_semaphores(shared_name);
            destroy_shared_state(shared);
            munmap(shared, sizeof(*shared));
            shm_unlink(shared_name);
            return EXIT_FAILURE;
        }
    }

    ProcessInfo processes[WORKER_PROCESS_COUNT] = {0};
    pid_t parent_pid = getpid();
    int children_created = 0;
    puts("=== AlanaOS Mini OS Task Manager ===");
    for (int index = 0; index < WORKER_PROCESS_COUNT; ++index) {
        processes[index].worker_id = index + 1;
        processes[index].parent_pid = parent_pid;
        processes[index].status = PROCESS_PENDING;
        processes[index].exit_code = -1;

        fflush(NULL);
        pid_t child_pid = fork();
        if (child_pid == -1) {
            perror("fork");
            processes[index].status = PROCESS_FAILED;
            failed = 1;
            continue;
        }
        if (child_pid == 0) {
            exec_worker(program_path, shared_name, pipes, index, getpid());
            _exit(EXEC_FAILURE_STATUS);
        }

        processes[index].pid = child_pid;
        processes[index].status = PROCESS_RUNNING;
        ++children_created;
        printf("[Main] Worker process %d started: PID %ld, PPID %ld.\n",
               index + 1, (long)child_pid, (long)parent_pid);
    }
    for (int index = 0; index < WORKER_PROCESS_COUNT; ++index) {
        if (close_fd(&pipes[index][1], "parent close pipe write end") == -1) {
            failed = 1;
        }
    }

    int expected_data[TASK_COUNT] = {0};
    int tasks_submitted = 0;
    for (int task_id = 1; task_id <= TASK_COUNT; ++task_id) {
        if (wait_semaphore(available_slots,
                           "sem_wait available_slots") == -1) {
            failed = 1;
            break;
        }
        if (lock_shared(shared) == -1) {
            failed = 1;
            post_semaphore(available_slots,
                           "sem_post available_slots rollback");
            break;
        }

        Task task = {
            .task_id = task_id,
            .data = 1000000 + task_id,
            .status = TASK_PENDING
        };
        snprintf(task.name, sizeof(task.name), "square task %d", task_id);
        expected_data[task_id - 1] = task.data;
        if (!enqueue(&shared->queue, &task)) {
            fprintf(stderr, "Queue full; task %d was not submitted.\n", task_id);
            failed = 1;
            unlock_shared(shared);
            post_semaphore(available_slots,
                           "sem_post available_slots rollback");
            break;
        }
        ++tasks_submitted;

        if (post_semaphore(available_tasks,
                           "sem_post available_tasks") == -1) {
            failed = 1;
        }
        printf("[Main] Submitted task %d (%s).\n", task.task_id, task.name);
        if (unlock_shared(shared) == -1) {
            failed = 1;
            break;
        }
    }

    if (lock_shared(shared) == 0) {
        shared->shutdown = 1;
        if (unlock_shared(shared) == -1) {
            failed = 1;
        }
    } else {
        failed = 1;
    }
    for (int index = 0; index < TOTAL_THREAD_COUNT; ++index) {
        if (post_semaphore(available_tasks,
                           "sem_post shutdown notification") == -1) {
            failed = 1;
        }
    }

    int result_count = 0;
    int seen[TASK_COUNT] = {0};
    int results_valid = 1;
    for (int process = 0; process < WORKER_PROCESS_COUNT; ++process) {
        ResultMessage message;
        int read_status;
        while ((read_status = read_result(pipes[process][0], &message)) == 1) {
            ++result_count;
            int valid_id = message.task_id >= 1 &&
                           message.task_id <= TASK_COUNT;
            int valid = valid_id && processes[process].pid > 0 &&
                        message.worker_pid == processes[process].pid &&
                        message.thread_id >= 1 &&
                        message.thread_id <= TOTAL_THREAD_COUNT &&
                        message.completion_status &&
                        message.result ==
                            (long long)expected_data[message.task_id - 1] *
                                expected_data[message.task_id - 1];
            if (valid_id) {
                ++seen[message.task_id - 1];
            }
            if (!valid) {
                results_valid = 0;
            }
            printf("[Result] Task %d | Worker PID %ld | Thread %d | "
                   "Result %lld | %s\n",
                   message.task_id, (long)message.worker_pid,
                   message.thread_id, message.result,
                   valid ? "COMPLETED" : "FAILED");
        }
        if (read_status == -1) {
            results_valid = 0;
            failed = 1;
        }
        if (close_fd(&pipes[process][0], "parent close pipe read end") == -1) {
            failed = 1;
        }
    }

    int successful_processes = 0;
    for (int index = 0; index < WORKER_PROCESS_COUNT; ++index) {
        if (processes[index].pid <= 0) {
            continue;
        }

        int status;
        pid_t waited;
        do {
            waited = waitpid(processes[index].pid, &status, 0);
        } while (waited == -1 && errno == EINTR);
        if (waited == -1) {
            perror("waitpid");
            processes[index].status = PROCESS_FAILED;
            failed = 1;
        } else {
            record_process_status(&processes[index], status);
            if (processes[index].status == PROCESS_COMPLETED) {
                ++successful_processes;
            } else {
                failed = 1;
            }
        }
    }

    int duplicates = 0;
    int missing = 0;
    for (int index = 0; index < TASK_COUNT; ++index) {
        if (seen[index] == 0) {
            ++missing;
        } else if (seen[index] > 1) {
            duplicates += seen[index] - 1;
        }
    }

    int completed_count = 0;
    int queue_empty = 0;
    int all_task_statuses_complete = 1;
    int threads_created = 0;
    int threads_joined = 0;
    int thread_ids_assigned = 0;
    if (lock_shared(shared) == 0) {
        completed_count = shared->completed_count;
        queue_empty = shared->queue.count == 0;
        threads_created = shared->threads_created;
        threads_joined = shared->threads_joined;
        thread_ids_assigned = shared->next_thread_id;
        for (int index = 0; index < TASK_COUNT; ++index) {
            if (shared->task_status[index] != TASK_COMPLETED) {
                all_task_statuses_complete = 0;
            }
        }
        if (unlock_shared(shared) == -1) {
            failed = 1;
        }
    } else {
        failed = 1;
        all_task_statuses_complete = 0;
    }

    int all_results_unique = result_count == TASK_COUNT &&
                             duplicates == 0 && missing == 0 && results_valid;
    int all_threads_finished = threads_created == TOTAL_THREAD_COUNT &&
                               threads_joined == TOTAL_THREAD_COUNT &&
                               thread_ids_assigned == TOTAL_THREAD_COUNT;
    int overall_success = tasks_submitted == TASK_COUNT &&
                          completed_count == TASK_COUNT && queue_empty &&
                          all_task_statuses_complete && all_results_unique &&
                          successful_processes == WORKER_PROCESS_COUNT &&
                          children_created == WORKER_PROCESS_COUNT &&
                          all_threads_finished && !failed;

    if (close_all_pipes(pipes) == -1) {
        failed = 1;
    }
    close_semaphores();
    if (unlink_semaphores(shared_name) == -1) {
        failed = 1;
    }
    if (destroy_shared_state(shared) == -1) {
        failed = 1;
    }
    if (munmap(shared, sizeof(*shared)) == -1) {
        perror("munmap");
        failed = 1;
    }
    if (shm_unlink(shared_name) == -1) {
        perror("shm_unlink");
        failed = 1;
    }

    overall_success = overall_success && !failed;
    printf("\n=== Final Integration Summary ===\n");
    printf("Tasks submitted: %d\n", tasks_submitted);
    printf("Tasks completed: %d\n", completed_count);
    printf("Results received through pipes: %d\n", result_count);
    printf("Duplicate results: %d | Missing task IDs: %d\n",
           duplicates, missing);
    for (int index = 0; index < WORKER_PROCESS_COUNT; ++index) {
        printf("Worker %d: PID %ld | PPID %ld | Status %s | Exit code %d | "
               "Signal %d | Collected %s\n",
               processes[index].worker_id, (long)processes[index].pid,
               (long)processes[index].parent_pid,
               process_status_name(processes[index].status),
               processes[index].exit_code,
               processes[index].termination_signal,
               processes[index].collected ? "YES" : "NO");
    }
    printf("Worker threads created: %d/%d | joined: %d/%d\n",
           threads_created, TOTAL_THREAD_COUNT,
           threads_joined, TOTAL_THREAD_COUNT);
    printf("Queue empty: %s\n", queue_empty ? "YES" : "NO");
    printf("Overall system status: %s\n",
           overall_success ? "PASSED" : "FAILED");

    return overall_success ? EXIT_SUCCESS : EXIT_FAILURE;
}

int main(int argc, char *argv[])
{
    (void)setvbuf(stdout, NULL, _IOLBF, 0);

    struct sigaction ignore_pipe;
    memset(&ignore_pipe, 0, sizeof(ignore_pipe));
    ignore_pipe.sa_handler = SIG_IGN;
    sigemptyset(&ignore_pipe.sa_mask);
    if (sigaction(SIGPIPE, &ignore_pipe, NULL) == -1) {
        perror("sigaction SIGPIPE");
        return EXIT_FAILURE;
    }

    if (argc > 1 && strcmp(argv[1], "--worker") == 0) {
        return run_worker_mode(argc, argv);
    }
    if (argc != 1) {
        fprintf(stderr, "Usage: %s [--worker ...]\n", argv[0]);
        return EXIT_FAILURE;
    }

    char path[PATH_MAX];
    if (executable_path(argv[0], path, sizeof(path)) == -1) {
        return EXIT_FAILURE;
    }
    return run_parent(path);
}
