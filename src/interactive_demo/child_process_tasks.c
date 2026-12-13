

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAX_CHILDREN 64
#define INPUT_LENGTH 512
#define FILE_PATH_LENGTH 256
#define RESULT_MESSAGE_LENGTH 192

/* Linux and macOS both hold at least this many bytes in a pipe. */
#define MIN_PIPE_CAPACITY 16384

typedef enum {
    TASK_SUM = 1,
    TASK_FACTORIAL = 2,
    TASK_WORD_COUNT = 3,
    TASK_PROCESS_LIST = 4
} TaskType;

/* Message sent from the parent to a worker through the request pipe. */
typedef struct {
    int id;
    TaskType type;
    long number;
    char file_path[FILE_PATH_LENGTH];
} TaskRequest;

/* Message sent from a worker to the parent through the result pipe. */
typedef struct {
    int task_id;
    TaskType type;
    pid_t worker_pid;
    int succeeded;                          /* 1 if the task worked, 0 if not */
    unsigned long long value;               /* sum, factorial, or word count */
    char message[RESULT_MESSAGE_LENGTH];    /* what was computed, or the error */
} TaskResult;

/*
 * Every worker writes to the same result pipe. A write of at most PIPE_BUF
 * bytes is atomic, so two workers' messages can never be mixed together.
 */
_Static_assert(sizeof(TaskResult) <= PIPE_BUF,
               "TaskResult must fit in one atomic pipe write");

/*
 * At exit the parent waits for running workers before reading their results.
 * If every worker's result fits in the pipe at once, no worker can block on
 * its write while the parent is waiting for it to exit.
 */
_Static_assert(sizeof(TaskResult) * MAX_CHILDREN <= MIN_PIPE_CAPACITY,
               "results of all workers must fit in the result pipe");

/* What the parent remembers about a child that has not been collected yet. */
typedef struct {
    pid_t pid;
    int task_id;
    TaskType type;
} ChildRecord;

static const char *task_type_name(TaskType type)
{
    switch (type) {
    case TASK_SUM:
        return "SUM";
    case TASK_FACTORIAL:
        return "FACTORIAL";
    case TASK_WORD_COUNT:
        return "WORD_COUNT";
    case TASK_PROCESS_LIST:
        return "PROCESS_LIST";
    default:
        return "UNKNOWN";
    }
}

/* Writes all size bytes to fd. Returns 0 on success, -1 on error. */
static int write_all(int fd, const void *data, size_t size)
{
    const char *bytes = data;

    while (size > 0) {
        ssize_t written = write(fd, bytes, size);

        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        bytes += written;
        size -= (size_t)written;
    }

    return 0;
}

/*
 * Reads exactly size bytes from fd. Returns 1 on success, 0 if the other end
 * closed the pipe before a whole message arrived, and -1 on error.
 */
static int read_all(int fd, void *data, size_t size)
{
    char *bytes = data;
    size_t total = 0;

    while (total < size) {
        ssize_t received = read(fd, bytes + total, size - total);

        if (received == 0) {
            return 0;
        }
        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        total += (size_t)received;
    }

    return 1;
}

static void calculate_sum(long number, TaskResult *result)
{
    unsigned long long sum = 0;

    if (number < 1) {
        snprintf(result->message, sizeof(result->message),
                 "N must be a positive number.");
        return;
    }

    for (long value = 1; value <= number; ++value) {
        if (sum > ULLONG_MAX - (unsigned long long)value) {
            snprintf(result->message, sizeof(result->message),
                     "sum overflow detected.");
            return;
        }
        sum += (unsigned long long)value;
    }

    result->succeeded = 1;
    result->value = sum;
    snprintf(result->message, sizeof(result->message),
             "sum from 1 to %ld", number);
}

static void calculate_factorial(long number, TaskResult *result)
{
    unsigned long long factorial = 1;

    if (number < 0 || number > 20) {
        snprintf(result->message, sizeof(result->message),
                 "factorial input must be between 0 and 20.");
        return;
    }

    for (long value = 2; value <= number; ++value) {
        factorial *= (unsigned long long)value;
    }

    result->succeeded = 1;
    result->value = factorial;
    snprintf(result->message, sizeof(result->message),
             "factorial of %ld", number);
}

static void count_words(const char *file_path, TaskResult *result)
{
    FILE *file = fopen(file_path, "r");
    unsigned long long word_count = 0;
    int inside_word = 0;
    int character;

    if (file == NULL) {
        snprintf(result->message, sizeof(result->message),
                 "cannot open '%.120s': %s", file_path, strerror(errno));
        return;
    }

    while ((character = fgetc(file)) != EOF) {
        if (isspace((unsigned char)character)) {
            inside_word = 0;
        } else if (!inside_word) {
            inside_word = 1;
            ++word_count;
        }
    }

    if (ferror(file)) {
        snprintf(result->message, sizeof(result->message),
                 "error while reading '%.120s'.", file_path);
        fclose(file);
        return;
    }

    fclose(file);
    result->succeeded = 1;
    result->value = word_count;
    snprintf(result->message, sizeof(result->message),
             "words in '%.150s'", file_path);
}

/* Runs the task in the worker and fills in the result to send back. */
static void execute_task(const TaskRequest *task, TaskResult *result)
{
    memset(result, 0, sizeof(*result));
    result->task_id = task->id;
    result->type = task->type;
    result->worker_pid = getpid();

    switch (task->type) {
    case TASK_SUM:
        calculate_sum(task->number, result);
        break;
    case TASK_FACTORIAL:
        calculate_factorial(task->number, result);
        break;
    case TASK_WORD_COUNT:
        count_words(task->file_path, result);
        break;
    default:
        snprintf(result->message, sizeof(result->message),
                 "unknown task type.");
        break;
    }
}

/*
 * Code that runs in the worker process. It receives its task through the
 * request pipe, runs it, and sends the result through the result pipe.
 * It never returns.
 */
static void run_worker(int request_fd, int result_fd)
{
    TaskRequest task;
    TaskResult result;

    if (read_all(request_fd, &task, sizeof(task)) != 1) {
        fprintf(stderr, "Worker %ld: no task received from the parent.\n",
                (long)getpid());
        _exit(EXIT_FAILURE);
    }
    close(request_fd);

    printf("Worker %ld received task %d (%s) from parent %ld through the request pipe.\n",
           (long)getpid(), task.id, task_type_name(task.type), (long)getppid());

    execute_task(&task, &result);

    if (write_all(result_fd, &result, sizeof(result)) != 0) {
        perror("Worker: cannot write to the result pipe");
        _exit(EXIT_FAILURE);
    }
    close(result_fd);

    fflush(NULL);
    _exit(result.succeeded ? EXIT_SUCCESS : EXIT_FAILURE);
}

/*
 * Reads one line into destination. Returns 1 on success, 0 if the line was
 * too long (the rest of it is discarded), and -1 at end of input.
 */
static int read_line(char *destination, size_t destination_size)
{
    if (fgets(destination, (int)destination_size, stdin) == NULL) {
        return -1;
    }

    size_t length = strcspn(destination, "\n");
    if (destination[length] == '\n') {
        destination[length] = '\0';
        return 1;
    }
    if (feof(stdin)) {
        return 1;
    }

    /* No newline: the line did not fit. Throw away the rest of it. */
    int character;
    while ((character = getchar()) != '\n' && character != EOF) {
    }
    return 0;
}

static int read_long(const char *prompt, long *value)
{
    char input[INPUT_LENGTH];
    char *end = NULL;

    printf("%s", prompt);
    int line_result = read_line(input, sizeof(input));
    if (line_result <= 0) {
        return line_result;
    }

    errno = 0;
    *value = strtol(input, &end, 10);
    if (errno != 0 || end == input) {
        return 0;
    }

    while (*end != '\0') {
        if (*end != ' ' && *end != '\t') {
            return 0;
        }
        ++end;
    }

    return 1;
}

static int read_file_path(char *destination, size_t destination_size)
{
    printf("Enter the text file path: ");
    if (read_line(destination, destination_size) != 1) {
        return 0;
    }

    return destination[0] != '\0';
}

/* Prints a result the parent received from a worker. */
static void report_task_result(const TaskResult *result)
{
    if (result->succeeded) {
        printf("Parent %ld received from worker %ld through the result pipe (task %d, %s): %s = %llu\n",
               (long)getpid(), (long)result->worker_pid, result->task_id,
               task_type_name(result->type), result->message, result->value);
    } else {
        printf("Parent %ld received from worker %ld through the result pipe (task %d, %s): FAILED, %s\n",
               (long)getpid(), (long)result->worker_pid, result->task_id,
               task_type_name(result->type), result->message);
    }
}

/*
 * Reads every result waiting in the result pipe. The read end is non-blocking,
 * so this returns at once when the pipe is empty instead of waiting.
 */
static void receive_results(int result_fd)
{
    for (;;) {
        TaskResult result;
        ssize_t received = read(result_fd, &result, sizeof(result));

        if (received == (ssize_t)sizeof(result)) {
            report_task_result(&result);
            continue;
        }
        if (received < 0 && errno == EINTR) {
            continue;
        }
        if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return; /* The pipe is empty. */
        }
        if (received < 0) {
            perror("Parent: cannot read the result pipe");
        } else if (received > 0) {
            fprintf(stderr, "Parent: received an incomplete result (%zd bytes).\n",
                    received);
        }
        return;
    }
}

/* Prints how a collected child ended, using the status from waitpid(). */
static void report_child_exit(const ChildRecord *child, int status)
{
    if (WIFEXITED(status)) {
        int exit_code = WEXITSTATUS(status);

        printf("Parent %ld collected child %ld (task %d, %s): %s, exit code %d.\n",
               (long)getpid(), (long)child->pid, child->task_id,
               task_type_name(child->type),
               exit_code == EXIT_SUCCESS ? "COMPLETED" : "FAILED",
               exit_code);
    } else if (WIFSIGNALED(status)) {
        printf("Parent %ld collected child %ld (task %d, %s): TERMINATED by signal %d.\n",
               (long)getpid(), (long)child->pid, child->task_id,
               task_type_name(child->type), WTERMSIG(status));
    }
}

/*
 * Collects children from the list with waitpid().
 * options == WNOHANG: collect only children that have already finished and
 *                     return at once (used while the menu is running).
 * options == 0:       block until every child has finished (used at exit).
 * Collected children are removed from the list, so it only holds live ones.
 */
static void collect_children(ChildRecord children[], size_t *child_count,
                             int options)
{
    size_t index = 0;

    while (index < *child_count) {
        int status = 0;
        pid_t result = waitpid(children[index].pid, &status, options);

        if (result == 0) {
            ++index; /* Still running: check it again next time. */
            continue;
        }
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("waitpid");
        } else {
            report_child_exit(&children[index], status);
        }

        /* Remove the collected child by moving the last one into its slot. */
        children[index] = children[--(*child_count)];
    }
}

/*
 * Reads waiting results, collects finished workers, then reads again.
 * A worker writes its result before it exits, so the result of every worker
 * collected here is already in the pipe for the second read.
 */
static void check_workers(ChildRecord children[], size_t *child_count,
                          int result_fd, int options)
{
    receive_results(result_fd);
    collect_children(children, child_count, options);
    receive_results(result_fd);
}

/*
 * Creates a worker for the task and sends it the task through a new request
 * pipe. result_pipe is the result pipe shared by all workers.
 */
static pid_t create_child_for_task(const TaskRequest *task,
                                   const int result_pipe[2])
{
    int request_pipe[2];

    if (pipe(request_pipe) < 0) {
        perror("pipe");
        return -1;
    }

    fflush(NULL);
    pid_t child_pid = fork();

    if (child_pid < 0) {
        perror("fork");
        close(request_pipe[0]);
        close(request_pipe[1]);
        return -1;
    }

    if (child_pid == 0) {
        close(request_pipe[1]); /* The worker only reads requests. */
        close(result_pipe[0]);  /* The worker only writes results. */
        run_worker(request_pipe[0], result_pipe[1]);
    }

    close(request_pipe[0]); /* The parent only writes requests. */

    printf("Parent %ld created worker %ld for task %d (%s).\n",
           (long)getpid(), (long)child_pid, task->id,
           task_type_name(task->type));

    if (write_all(request_pipe[1], task, sizeof(*task)) != 0) {
        perror("Parent: cannot write to the request pipe");
    } else {
        printf("Parent %ld sent task %d to worker %ld through the request pipe.\n",
               (long)getpid(), task->id, (long)child_pid);
    }

    /* Closing the write end now means later workers do not inherit it. */
    close(request_pipe[1]);
    return child_pid;
}

/*
 * Menu option 4. A child replaces itself with the system "ps" program using
 * execvp(). The table lists the parent, every task child still running, and
 * the ps child itself. The PPID column shows the parent-child relationship,
 * and the STAT column shows that no finished task was left as a zombie
 * (state Z), because finished children are collected before ps runs.
 * The parent waits for this child before showing the menu again so that the
 * table is not mixed with the menu text.
 */
static void show_process_list(int task_id, ChildRecord children[],
                              size_t *child_count, int result_fd)
{
    check_workers(children, child_count, result_fd, WNOHANG);

    fflush(NULL);
    pid_t child_pid = fork();

    if (child_pid < 0) {
        perror("fork");
        return;
    }

    if (child_pid == 0) {
        /* Build "parent,self,child1,child2,..." for ps -p. */
        char pid_list[(MAX_CHILDREN + 2) * 24];
        int length = snprintf(pid_list, sizeof(pid_list), "%ld,%ld",
                              (long)getppid(), (long)getpid());

        for (size_t i = 0; i < *child_count; ++i) {
            length += snprintf(pid_list + length, sizeof(pid_list) - (size_t)length,
                               ",%ld", (long)children[i].pid);
        }

        char *ps_args[] = {"ps", "-o", "pid,ppid,stat,comm", "-p", pid_list, NULL};

        printf("Child %ld started task %d (%s). Parent PID: %ld\n",
               (long)getpid(), task_id, task_type_name(TASK_PROCESS_LIST),
               (long)getppid());
        printf("Child %ld: replacing itself with 'ps' using execvp().\n\n",
               (long)getpid());
        fflush(stdout);

        /* The result pipe is marked close-on-exec, so ps does not inherit it.
         * An ignored signal stays ignored across exec, so give ps the normal
         * SIGPIPE behaviour back. */
        signal(SIGPIPE, SIG_DFL);
        execvp(ps_args[0], ps_args);

        /* execvp() only returns if the program could not be started. */
        perror("execvp");
        _exit(127);
    }

    printf("Parent %ld created child %ld for task %d (%s).\n",
           (long)getpid(), (long)child_pid, task_id,
           task_type_name(TASK_PROCESS_LIST));

    ChildRecord record = {child_pid, task_id, TASK_PROCESS_LIST};
    size_t count = 1;
    collect_children(&record, &count, 0);
}

/*
 * Creates the result pipe shared by all workers. Both ends are closed when a
 * child runs execvp(), and the read end is non-blocking so the parent can
 * check for results without waiting.
 */
static int create_result_pipe(int result_pipe[2])
{
    if (pipe(result_pipe) < 0) {
        perror("pipe");
        return -1;
    }

    int read_flags = fcntl(result_pipe[0], F_GETFL);
    if (read_flags < 0
        || fcntl(result_pipe[0], F_SETFL, read_flags | O_NONBLOCK) < 0
        || fcntl(result_pipe[0], F_SETFD, FD_CLOEXEC) < 0
        || fcntl(result_pipe[1], F_SETFD, FD_CLOEXEC) < 0) {
        perror("fcntl");
        close(result_pipe[0]);
        close(result_pipe[1]);
        return -1;
    }

    return 0;
}

static void print_menu(void)
{
    puts("\n=== Mini OS Independent Task Demo ===");
    puts("1. Calculate sum from 1 to N");
    puts("2. Calculate factorial");
    puts("3. Count words in a text file");
    puts("4. Show process list (runs 'ps' with execvp)");
    puts("0. Exit");
}

int main(void)
{
    ChildRecord children[MAX_CHILDREN];
    size_t child_count = 0;
    int next_task_id = 1;
    int result_pipe[2];

    /* Print each line as soon as it is written, even when output is piped. */
    setvbuf(stdout, NULL, _IOLBF, 0);

    /*
     * If a worker ends before reading its request, writing to its pipe would
     * raise SIGPIPE and stop the parent. Ignoring it makes write() fail with
     * EPIPE instead, which the parent reports.
     */
    signal(SIGPIPE, SIG_IGN);

    if (create_result_pipe(result_pipe) < 0) {
        return EXIT_FAILURE;
    }

    printf("Mini OS parent process started. PID: %ld | Parent PID (shell): %ld\n",
           (long)getpid(), (long)getppid());

    for (;;) {
        TaskRequest task = {0};
        long menu_choice = 0;

        /* Read results and collect finished workers so none stays a zombie. */
        check_workers(children, &child_count, result_pipe[0], WNOHANG);

        print_menu();
        int choice_result = read_long("Choose an option: ", &menu_choice);

        if (choice_result < 0) {
            break;
        }
        if (choice_result == 0) {
            puts("Invalid input. Please enter a number.");
            continue;
        }
        if (menu_choice == 0) {
            break;
        }
        if (menu_choice < TASK_SUM || menu_choice > TASK_PROCESS_LIST) {
            puts("Unknown menu option.");
            continue;
        }

        task.id = next_task_id;
        task.type = (TaskType)menu_choice;

        if (task.type == TASK_PROCESS_LIST) {
            show_process_list(task.id, children, &child_count, result_pipe[0]);
            ++next_task_id;
            continue;
        }

        if (child_count == MAX_CHILDREN) {
            puts("Too many tasks are still running. Try again when some finish.");
            continue;
        }

        if (task.type == TASK_SUM) {
            if (read_long("Enter a positive N: ", &task.number) != 1) {
                puts("Invalid number.");
                continue;
            }
        } else if (task.type == TASK_FACTORIAL) {
            if (read_long("Enter N (0-20): ", &task.number) != 1) {
                puts("Invalid number.");
                continue;
            }
        } else if (!read_file_path(task.file_path, sizeof(task.file_path))) {
            puts("Invalid file path.");
            continue;
        }

        pid_t child_pid = create_child_for_task(&task, result_pipe);
        if (child_pid > 0) {
            children[child_count++] = (ChildRecord){child_pid, task.id, task.type};
            ++next_task_id;

            /* Give a quick task a moment to finish so its result and its
             * collection appear before the menu. Long tasks keep running. */
            struct timespec pause = {0, 100000000};
            nanosleep(&pause, NULL);
        }
    }

    printf("Parent is waiting for %zu running worker process(es).\n", child_count);
    check_workers(children, &child_count, result_pipe[0], 0);
    close(result_pipe[0]);
    close(result_pipe[1]);
    puts("All worker processes have finished and been collected.");
    return EXIT_SUCCESS;
}
