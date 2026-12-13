

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <limits.h>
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
#define RESULT_MESSAGE_LENGTH 384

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

/* What the parent remembers about a child that has not been collected yet. */
typedef struct {
    pid_t pid;
    int task_id;
    TaskType type;
    int result_fd;  /* read end of the worker's result pipe, or -1 if none */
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
                 "cannot open '%s': %s", file_path, strerror(errno));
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
                 "error while reading '%s'.", file_path);
        fclose(file);
        return;
    }

    fclose(file);
    result->succeeded = 1;
    result->value = word_count;
    snprintf(result->message, sizeof(result->message),
             "words in '%s'", file_path);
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

    /* Wait for the parent to send the task. A message this small is written
     * in one piece, so one read() receives all of it. */
    if (read(request_fd, &task, sizeof(task)) != (ssize_t)sizeof(task)) {
        fprintf(stderr, "Worker %ld: no task received from the parent.\n",
                (long)getpid());
        _exit(EXIT_FAILURE);
    }
    close(request_fd);

    printf("Worker %ld received task %d (%s) from parent %ld through the request pipe.\n",
           (long)getpid(), task.id, task_type_name(task.type), (long)getppid());

    execute_task(&task, &result);

    if (write(result_fd, &result, sizeof(result)) != (ssize_t)sizeof(result)) {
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
 * Reads the result of a worker that has just been collected, then closes its
 * result pipe. The worker has exited, so this read never waits: it returns the
 * result, or 0 (end of file) if the worker ended without sending one.
 */
static void receive_result(const ChildRecord *child)
{
    TaskResult result;
    ssize_t received = read(child->result_fd, &result, sizeof(result));

    if (received == (ssize_t)sizeof(result)) {
        report_task_result(&result);
    } else {
        printf("Parent %ld received no result from worker %ld (task %d).\n",
               (long)getpid(), (long)child->pid, child->task_id);
    }

    close(child->result_fd);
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
 * The result of each collected worker is read from its result pipe.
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
            if (children[index].result_fd >= 0) {
                close(children[index].result_fd);
            }
        } else {
            if (children[index].result_fd >= 0) {
                receive_result(&children[index]);
            }
            report_child_exit(&children[index], status);
        }

        /* Remove the collected child by moving the last one into its slot. */
        children[index] = children[--(*child_count)];
    }
}

/*
 * Creates a worker for the task with two pipes: a request pipe that carries
 * the task to the worker, and a result pipe that carries the result back.
 * Returns the worker's PID and stores the read end of its result pipe in
 * result_fd, or returns -1 if the worker could not be created.
 */
static pid_t create_child_for_task(const TaskRequest *task, int *result_fd)
{
    int request_pipe[2]; /* [0] read end, [1] write end */
    int result_pipe[2];

    if (pipe(request_pipe) < 0) {
        perror("pipe");
        return -1;
    }
    if (pipe(result_pipe) < 0) {
        perror("pipe");
        close(request_pipe[0]);
        close(request_pipe[1]);
        return -1;
    }

    fflush(NULL);
    pid_t child_pid = fork();

    if (child_pid < 0) {
        perror("fork");
        close(request_pipe[0]);
        close(request_pipe[1]);
        close(result_pipe[0]);
        close(result_pipe[1]);
        return -1;
    }

    if (child_pid == 0) {
        close(request_pipe[1]); /* The worker only reads requests. */
        close(result_pipe[0]);  /* The worker only writes results. */
        run_worker(request_pipe[0], result_pipe[1]);
    }

    close(request_pipe[0]); /* The parent only writes requests. */
    close(result_pipe[1]);  /* The parent only reads results. */

    printf("Parent %ld created worker %ld for task %d (%s).\n",
           (long)getpid(), (long)child_pid, task->id,
           task_type_name(task->type));

    if (write(request_pipe[1], task, sizeof(*task)) != (ssize_t)sizeof(*task)) {
        perror("Parent: cannot write to the request pipe");
    } else {
        printf("Parent %ld sent task %d to worker %ld through the request pipe.\n",
               (long)getpid(), task->id, (long)child_pid);
    }
    close(request_pipe[1]); /* The task has been sent. */

    *result_fd = result_pipe[0];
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
                              size_t *child_count)
{
    collect_children(children, child_count, WNOHANG);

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

        execvp(ps_args[0], ps_args);

        /* execvp() only returns if the program could not be started. */
        perror("execvp");
        _exit(127);
    }

    printf("Parent %ld created child %ld for task %d (%s).\n",
           (long)getpid(), (long)child_pid, task_id,
           task_type_name(TASK_PROCESS_LIST));

    ChildRecord record = {child_pid, task_id, TASK_PROCESS_LIST, -1};
    size_t count = 1;
    collect_children(&record, &count, 0);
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

    /* Print each line as soon as it is written, even when output is piped. */
    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("Mini OS parent process started. PID: %ld | Parent PID (shell): %ld\n",
           (long)getpid(), (long)getppid());

    for (;;) {
        TaskRequest task = {0};
        long menu_choice = 0;

        /* Collect finished workers and read their results, so none stays a
         * zombie. */
        collect_children(children, &child_count, WNOHANG);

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
            show_process_list(task.id, children, &child_count);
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

        int result_fd = -1;
        pid_t child_pid = create_child_for_task(&task, &result_fd);
        if (child_pid > 0) {
            children[child_count++] =
                (ChildRecord){child_pid, task.id, task.type, result_fd};
            ++next_task_id;

            /* Give a quick task a moment to finish so its result and its
             * collection appear before the menu. Long tasks keep running. */
            struct timespec pause = {0, 100000000};
            nanosleep(&pause, NULL);
        }
    }

    printf("Parent is waiting for %zu running worker process(es).\n", child_count);
    collect_children(children, &child_count, 0);
    puts("All worker processes have finished and been collected.");
    return EXIT_SUCCESS;
}
