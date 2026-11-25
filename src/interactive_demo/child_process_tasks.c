/*
 * File: child_process_tasks.c
 * Project: Mini OS Task Manager
 * Topic: Processes and System Calls
 * Task: Create child processes to execute independent tasks
 *
 * The parent displays a menu and creates one child process for every selected
 * task. The child independently performs Sum, Factorial, or Word Count and
 * reports the result through its exit code. The parent collects every finished
 * child with waitpid() each time the menu is shown, so no zombie processes are
 * left behind while the menu is running.
 */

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

typedef enum {
    TASK_SUM = 1,
    TASK_FACTORIAL = 2,
    TASK_WORD_COUNT = 3,
    TASK_PROCESS_LIST = 4
} TaskType;

typedef struct {
    int id;
    TaskType type;
    long number;
    char file_path[FILE_PATH_LENGTH];
} TaskRequest;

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

static int calculate_sum(long number)
{
    long long sum = 0;

    if (number < 1) {
        fprintf(stderr, "Child: N must be a positive number.\n");
        return EXIT_FAILURE;
    }

    for (long value = 1; value <= number; ++value) {
        if (sum > LLONG_MAX - value) {
            fprintf(stderr, "Child: sum overflow detected.\n");
            return EXIT_FAILURE;
        }
        sum += value;
    }

    printf("Child %ld: sum from 1 to %ld = %lld\n",
           (long)getpid(), number, sum);
    return EXIT_SUCCESS;
}

static int calculate_factorial(long number)
{
    unsigned long long result = 1;

    if (number < 0 || number > 20) {
        fprintf(stderr, "Child: factorial input must be between 0 and 20.\n");
        return EXIT_FAILURE;
    }

    for (long value = 2; value <= number; ++value) {
        result *= (unsigned long long)value;
    }

    printf("Child %ld: factorial of %ld = %llu\n",
           (long)getpid(), number, result);
    return EXIT_SUCCESS;
}

static int count_words(const char *file_path)
{
    FILE *file = fopen(file_path, "r");
    unsigned long word_count = 0;
    int inside_word = 0;
    int character;

    if (file == NULL) {
        fprintf(stderr, "Child: cannot open '%s': %s\n",
                file_path, strerror(errno));
        return EXIT_FAILURE;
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
        fprintf(stderr, "Child: error while reading '%s'.\n", file_path);
        fclose(file);
        return EXIT_FAILURE;
    }

    fclose(file);
    printf("Child %ld: file '%s' contains %lu words.\n",
           (long)getpid(), file_path, word_count);
    return EXIT_SUCCESS;
}

static int execute_task(const TaskRequest *task)
{
    printf("Child %ld started task %d (%s). Parent PID: %ld\n",
           (long)getpid(), task->id, task_type_name(task->type),
           (long)getppid());

    switch (task->type) {
    case TASK_SUM:
        return calculate_sum(task->number);
    case TASK_FACTORIAL:
        return calculate_factorial(task->number);
    case TASK_WORD_COUNT:
        return count_words(task->file_path);
    default:
        fprintf(stderr, "Child: unknown task type.\n");
        return EXIT_FAILURE;
    }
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

static pid_t create_child_for_task(const TaskRequest *task)
{
    fflush(NULL);
    pid_t child_pid = fork();

    if (child_pid < 0) {
        perror("fork");
        return -1;
    }

    if (child_pid == 0) {
        int result = execute_task(task);
        fflush(NULL);
        _exit(result);
    }

    printf("Parent %ld created child %ld for task %d (%s).\n",
           (long)getpid(), (long)child_pid, task->id,
           task_type_name(task->type));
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

    ChildRecord record = {child_pid, task_id, TASK_PROCESS_LIST};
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

        /* Collect any child that has finished so it does not stay a zombie. */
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

        pid_t child_pid = create_child_for_task(&task);
        if (child_pid > 0) {
            children[child_count++] = (ChildRecord){child_pid, task.id, task.type};
            ++next_task_id;

            /* Give a quick task a moment to finish so its output and its
             * collection appear before the menu. Long tasks keep running. */
            struct timespec pause = {0, 100000000};
            nanosleep(&pause, NULL);
        }
    }

    printf("Parent is waiting for %zu running child process(es).\n", child_count);
    collect_children(children, &child_count, 0);
    puts("All child processes have finished and been collected.");
    return EXIT_SUCCESS;
}
