#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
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
#define PROCESS_COUNT 2
#define THREADS_PER_PROCESS 2
#define TOTAL_THREADS (PROCESS_COUNT * THREADS_PER_PROCESS)
#define TASK_NAME_LENGTH 32

typedef enum {
    TASK_PENDING,
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED
} TaskStatus;

typedef struct {
    int task_id;
    int data;
    int priority;
    TaskStatus status;
    char task_name[TASK_NAME_LENGTH];
} Task;

typedef struct {
    Task tasks[QUEUE_CAPACITY];
    int front;
    int rear;
    int count;
} TaskQueue;

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t queue_condition;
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
    SharedState *shared;
    int result_fd;
    pthread_mutex_t result_mutex;
} ProcessContext;

typedef struct {
    ProcessContext *process;
    int thread_id;
    int failed;
} ThreadContext;

static sem_t *available_slots_sem;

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

static int wait_for_slot(sem_t *available_slots)
{
    while (sem_wait(available_slots) == -1) {
        if (errno == EINTR) {
            continue;
        }
        perror("sem_wait available_slots");
        return -1;
    }
    return 0;
}

static int post_slot(sem_t *available_slots)
{
    if (sem_post(available_slots) == -1) {
        perror("sem_post available_slots");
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

static int write_full(int fd, const void *data, size_t size)
{
    const unsigned char *bytes = data;
    size_t written = 0;

    while (written < size) {
        ssize_t amount = write(fd, bytes + written, size - written);
        if (amount > 0) {
            written += (size_t)amount;
        } else if (amount == -1 && errno == EINTR) {
            continue;
        } else {
            if (amount == 0) {
                errno = EIO;
            }
            perror("write result pipe");
            return -1;
        }
    }
    return 0;
}

/* Returns 1 for a complete message, 0 for EOF, and -1 for an error. */
static int read_result(int fd, ResultMessage *message)
{
    unsigned char *bytes = (unsigned char *)message;
    size_t received = 0;

    while (received < sizeof(*message)) {
        ssize_t amount = read(fd, bytes + received,
                              sizeof(*message) - received);
        if (amount > 0) {
            received += (size_t)amount;
        } else if (amount == -1 && errno == EINTR) {
            continue;
        } else if (amount == 0 && received == 0) {
            return 0;
        } else if (amount == 0) {
            fprintf(stderr, "Truncated result message at end of pipe.\n");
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

    pthread_condattr_t condition_attributes;
    error = pthread_condattr_init(&condition_attributes);
    if (error != 0) {
        report_pthread_error("pthread_condattr_init", error);
        pthread_mutex_destroy(&shared->mutex);
        return -1;
    }
    error = pthread_condattr_setpshared(&condition_attributes,
                                        PTHREAD_PROCESS_SHARED);
    if (error != 0) {
        report_pthread_error("pthread_condattr_setpshared", error);
        pthread_condattr_destroy(&condition_attributes);
        pthread_mutex_destroy(&shared->mutex);
        return -1;
    }
    error = pthread_cond_init(&shared->queue_condition,
                              &condition_attributes);
    pthread_condattr_destroy(&condition_attributes);
    if (error != 0) {
        report_pthread_error("pthread_cond_init", error);
        pthread_mutex_destroy(&shared->mutex);
        return -1;
    }

    char sem_name[32];
    snprintf(sem_name, sizeof sem_name, "/alana_p2_%ld", (long)getpid());
    available_slots_sem = sem_open(sem_name, O_CREAT | O_EXCL, 0600, QUEUE_CAPACITY);
    if (available_slots_sem == SEM_FAILED) {
        perror("sem_open available_slots");
        pthread_cond_destroy(&shared->queue_condition);
        pthread_mutex_destroy(&shared->mutex);
        return -1;
    }
    if (sem_unlink(sem_name) == -1) {
        perror("sem_unlink available_slots");
    }

    for (int index = 0; index < TASK_COUNT; ++index) {
        shared->task_status[index] = TASK_PENDING;
    }
    return 0;
}

static int destroy_shared_state(SharedState *shared)
{
    int failed = 0;
    if (sem_close(available_slots_sem) == -1) {
        perror("sem_close available_slots");
        failed = 1;
    }
    int error = pthread_cond_destroy(&shared->queue_condition);
    if (error != 0) {
        report_pthread_error("pthread_cond_destroy", error);
        failed = 1;
    }
    error = pthread_mutex_destroy(&shared->mutex);
    if (error != 0) {
        report_pthread_error("pthread_mutex_destroy", error);
        failed = 1;
    }
    return failed ? -1 : 0;
}

static int close_unused_child_pipes(int pipes[PROCESS_COUNT][2],
                                    int worker_process)
{
    int failed = 0;
    for (int process = 0; process < PROCESS_COUNT; ++process) {
        if (close_fd(&pipes[process][0], "child close pipe read end") == -1) {
            failed = 1;
        }
        if (process != worker_process &&
            close_fd(&pipes[process][1], "child close unrelated pipe") == -1) {
            failed = 1;
        }
    }
    return failed ? -1 : 0;
}

static int calculate_task(const Task *task, long long *result)
{
    if (task->task_id < 1 || task->task_id > TASK_COUNT ||
        task->data < 0 || result == NULL) {
        return 0;
    }

    /* Add data to itself data times to calculate data squared. */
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

    printf("[Worker %d | PID %ld] Started.\n",
           worker->thread_id, (long)getpid());

    for (;;) {
        if (lock_shared(shared) == -1) {
            worker->failed = 1;
            return NULL;
        }

        while (shared->queue.count == 0 && !shared->shutdown) {
            int error = pthread_cond_wait(&shared->queue_condition,
                                          &shared->mutex);
            if (error != 0) {
                report_pthread_error("pthread_cond_wait", error);
                worker->failed = 1;
                unlock_shared(shared);
                return NULL;
            }
        }

        if (shared->queue.count == 0 && shared->shutdown) {
            if (unlock_shared(shared) == -1) {
                worker->failed = 1;
            }
            break;
        }

        Task task;
        if (!dequeue(&shared->queue, &task)) {
            if (unlock_shared(shared) == -1) {
                worker->failed = 1;
                return NULL;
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

        if (post_slot(available_slots_sem) == -1) {
            worker->failed = 1;
        }

        printf("[Worker %d | PID %ld] Processing task %d.\n",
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
        printf("[Worker %d | PID %ld] Task %d: %lld (%s).\n",
               worker->thread_id, (long)getpid(), task.task_id, result,
               success ? "COMPLETED" : "FAILED");

        if (send_result(worker->process, &message) == -1) {
            worker->failed = 1;
        }
    }

    printf("[Worker %d | PID %ld] Exiting.\n",
           worker->thread_id, (long)getpid());
    return NULL;
}

static void worker_process(SharedState *shared,
                           int pipes[PROCESS_COUNT][2], int process_index)
{
    int failed = close_unused_child_pipes(pipes, process_index) == -1;
    ProcessContext process = {
        .shared = shared,
        .result_fd = pipes[process_index][1]
    };

    int error = pthread_mutex_init(&process.result_mutex, NULL);
    if (error != 0) {
        report_pthread_error("pthread_mutex_init result pipe", error);
        close_fd(&pipes[process_index][1], "child close result pipe");
        _exit(EXIT_FAILURE);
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
        report_pthread_error("pthread_mutex_destroy result pipe", error);
        failed = 1;
    }

    fflush(NULL);
    if (close_fd(&pipes[process_index][1],
                 "child close result pipe write end") == -1) {
        failed = 1;
    }
    _exit(failed ? EXIT_FAILURE : EXIT_SUCCESS);
}

static int close_all_pipes(int pipes[PROCESS_COUNT][2])
{
    int failed = 0;
    for (int process = 0; process < PROCESS_COUNT; ++process) {
        if (close_fd(&pipes[process][0], "close result pipe read end") == -1) {
            failed = 1;
        }
        if (close_fd(&pipes[process][1], "close result pipe write end") == -1) {
            failed = 1;
        }
    }
    return failed ? -1 : 0;
}

int main(void)
{
    (void)setvbuf(stdout, NULL, _IOLBF, 0);
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal SIGPIPE");
        return EXIT_FAILURE;
    }

    char shared_memory_name[64];
    int name_length = snprintf(shared_memory_name, sizeof(shared_memory_name),
                               "/alanaos_p2_%ld", (long)getpid());
    if (name_length < 0 || (size_t)name_length >= sizeof(shared_memory_name)) {
        fprintf(stderr, "Could not create shared memory name.\n");
        return EXIT_FAILURE;
    }

    int shared_fd = shm_open(shared_memory_name,
                             O_CREAT | O_EXCL | O_RDWR, 0600);
    if (shared_fd == -1) {
        perror("shm_open");
        return EXIT_FAILURE;
    }
    if (ftruncate(shared_fd, (off_t)sizeof(SharedState)) == -1) {
        perror("ftruncate");
        close(shared_fd);
        shm_unlink(shared_memory_name);
        return EXIT_FAILURE;
    }

    SharedState *shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE,
                               MAP_SHARED, shared_fd, 0);
    if (shared == MAP_FAILED) {
        perror("mmap");
        close(shared_fd);
        shm_unlink(shared_memory_name);
        return EXIT_FAILURE;
    }

    int failed = 0;
    if (close(shared_fd) == -1) {
        perror("close shared memory descriptor");
        failed = 1;
    }
    if (initialize_shared_state(shared) == -1) {
        munmap(shared, sizeof(*shared));
        shm_unlink(shared_memory_name);
        return EXIT_FAILURE;
    }

    int pipes[PROCESS_COUNT][2];
    for (int process = 0; process < PROCESS_COUNT; ++process) {
        pipes[process][0] = -1;
        pipes[process][1] = -1;
    }
    for (int process = 0; process < PROCESS_COUNT; ++process) {
        if (pipe(pipes[process]) == -1) {
            perror("pipe result channel");
            close_all_pipes(pipes);
            destroy_shared_state(shared);
            munmap(shared, sizeof(*shared));
            shm_unlink(shared_memory_name);
            return EXIT_FAILURE;
        }
    }

    pid_t child_pids[PROCESS_COUNT] = {-1, -1};
    int children_created = 0;
    puts("=== AlanaOS Phase 2 Integration ===");
    for (int process = 0; process < PROCESS_COUNT; ++process) {
        fflush(NULL);
        pid_t child_pid = fork();
        if (child_pid == -1) {
            perror("fork");
            failed = 1;
            continue;
        }
        if (child_pid == 0) {
            worker_process(shared, pipes, process);
            _exit(EXIT_FAILURE);
        }

        child_pids[process] = child_pid;
        ++children_created;
        printf("[Main] Started worker process %d, PID %ld.\n",
               process + 1, (long)child_pid);
    }

    for (int process = 0; process < PROCESS_COUNT; ++process) {
        if (close_fd(&pipes[process][1],
                     "parent close result pipe write end") == -1) {
            failed = 1;
        }
    }

    int expected_data[TASK_COUNT] = {0};
    for (int task_id = 1; task_id <= TASK_COUNT; ++task_id) {
        if (wait_for_slot(available_slots_sem) == -1) {
            failed = 1;
            break;
        }
        if (lock_shared(shared) == -1) {
            failed = 1;
            post_slot(available_slots_sem);
            break;
        }

        Task task = {
            .task_id = task_id,
            .data = 1000000 + task_id,
            .priority = task_id % 5 + 1,
            .status = TASK_PENDING
        };
        snprintf(task.task_name, sizeof(task.task_name), "square task %d",
                 task_id);
        expected_data[task_id - 1] = task.data;

        if (!enqueue(&shared->queue, &task)) {
            fprintf(stderr, "Queue full; task %d was not enqueued.\n", task_id);
            failed = 1;
            unlock_shared(shared);
            post_slot(available_slots_sem);
            break;
        }

        int error = pthread_cond_signal(&shared->queue_condition);
        if (error != 0) {
            report_pthread_error("pthread_cond_signal", error);
            failed = 1;
        }
        printf("[Main] Enqueued task %d (%s).\n",
               task.task_id, task.task_name);
        if (unlock_shared(shared) == -1) {
            failed = 1;
            break;
        }
    }

    if (lock_shared(shared) == 0) {
        shared->shutdown = 1;
        int error = pthread_cond_broadcast(&shared->queue_condition);
        if (error != 0) {
            report_pthread_error("pthread_cond_broadcast shutdown", error);
            failed = 1;
        }
        if (unlock_shared(shared) == -1) {
            failed = 1;
        }
    } else {
        failed = 1;
    }

    int result_count = 0;
    int seen_tasks[TASK_COUNT] = {0};
    for (int process = 0; process < PROCESS_COUNT; ++process) {
        ResultMessage message;
        int read_status;
        while ((read_status = read_result(pipes[process][0], &message)) == 1) {
            ++result_count;
            int valid_id = message.task_id >= 1 &&
                           message.task_id <= TASK_COUNT;
            int valid = valid_id && child_pids[process] > 0 &&
                        message.worker_pid == child_pids[process] &&
                        message.thread_id >= 1 &&
                        message.thread_id <= TOTAL_THREADS &&
                        message.completion_status &&
                        message.result ==
                            (long long)expected_data[message.task_id - 1] *
                                expected_data[message.task_id - 1];
            if (valid_id) {
                ++seen_tasks[message.task_id - 1];
            }
            printf("[Result] Task %d | PID %ld | Thread %d | Result %lld | %s\n",
                   message.task_id, (long)message.worker_pid,
                   message.thread_id, message.result,
                   valid ? "COMPLETED" : "FAILED");
            if (!valid) {
                failed = 1;
            }
        }
        if (read_status == -1) {
            failed = 1;
        }
        if (close_fd(&pipes[process][0], "parent close result pipe read end")
            == -1) {
            failed = 1;
        }
    }

    int children_successful = 1;
    for (int process = 0; process < PROCESS_COUNT; ++process) {
        if (child_pids[process] <= 0) {
            children_successful = 0;
            continue;
        }

        int status;
        pid_t waited;
        do {
            waited = waitpid(child_pids[process], &status, 0);
        } while (waited == -1 && errno == EINTR);

        if (waited == -1) {
            perror("waitpid");
            children_successful = 0;
            failed = 1;
        } else if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
            fprintf(stderr, "Worker process %d exited unsuccessfully.\n",
                    process + 1);
            children_successful = 0;
            failed = 1;
        }
    }

    int shared_tasks_complete = 0;
    int threads_complete = 0;
    if (lock_shared(shared) == 0) {
        shared_tasks_complete = shared->completed_count == TASK_COUNT &&
                                shared->queue.count == 0;
        threads_complete = shared->threads_created == TOTAL_THREADS &&
                           shared->threads_joined == TOTAL_THREADS &&
                           shared->next_thread_id == TOTAL_THREADS;
        for (int task = 0; task < TASK_COUNT; ++task) {
            if (shared->task_status[task] != TASK_COMPLETED) {
                shared_tasks_complete = 0;
            }
        }
        if (unlock_shared(shared) == -1) {
            failed = 1;
        }
    } else {
        failed = 1;
    }

    int results_complete = result_count == TASK_COUNT;
    for (int task = 0; task < TASK_COUNT; ++task) {
        if (seen_tasks[task] != 1) {
            results_complete = 0;
        }
    }

    printf("\n=== Final Summary ===\n");
    printf("Tasks completed: %d/%d; results received: %d/%d.\n",
           shared->completed_count, TASK_COUNT, result_count, TASK_COUNT);
    printf("Worker threads created/joined: %d/%d; child processes successful: %s.\n",
           shared->threads_created, shared->threads_joined,
           children_successful && children_created == PROCESS_COUNT
               ? "2/2" : "NO");

    close_all_pipes(pipes);
    if (children_created != PROCESS_COUNT || !children_successful ||
        !shared_tasks_complete || !threads_complete || !results_complete) {
        failed = 1;
    }

    if (destroy_shared_state(shared) == -1) {
        failed = 1;
    }
    if (munmap(shared, sizeof(*shared)) == -1) {
        perror("munmap");
        failed = 1;
    }
    if (shm_unlink(shared_memory_name) == -1) {
        perror("shm_unlink");
        failed = 1;
    }

    puts(failed ? "Overall status: FAILED." : "Overall status: SUCCESS.");
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
