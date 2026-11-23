#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_CHILDREN 64
#define INPUT_LENGTH 512
#define FILE_PATH_LENGTH 256

typedef enum {
    TASK_SUM = 1,
    TASK_FACTORIAL = 2,
    TASK_WORD_COUNT = 3
} TaskType;

typedef struct {
    int id;
    TaskType type;
    long number;
    char file_path[FILE_PATH_LENGTH];
} TaskRequest;

typedef enum {
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED,
    TASK_TERMINATED,
    TASK_WAIT_ERROR
} TaskStatus;

typedef struct {
    int id;
    pid_t pid;
    TaskStatus status;
} TaskProcess;

static const char *task_type_name(TaskType type)
{
    switch (type) {
    case TASK_SUM:
        return "SUM";
    case TASK_FACTORIAL:
        return "FACTORIAL";
    case TASK_WORD_COUNT:
        return "WORD_COUNT";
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

static int read_long(const char *prompt, long *value)
{
    char input[INPUT_LENGTH];
    char *end = NULL;

    printf("%s", prompt);
    if (fgets(input, sizeof(input), stdin) == NULL) {
        return feof(stdin) ? -1 : 0;
    }

    errno = 0;
    *value = strtol(input, &end, 10);
    if (errno != 0 || end == input) {
        return 0;
    }

    while (*end != '\0') {
        if (*end != ' ' && *end != '\t' && *end != '\n') {
            return 0;
        }
        ++end;
    }

    return 1;
}

static int read_file_path(char *destination, size_t destination_size)
{
    printf("Enter the text file path: ");
    if (fgets(destination, destination_size, stdin) == NULL) {
        return 0;
    }

    destination[strcspn(destination, "\n")] = '\0';
    return destination[0] != '\0';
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

static void monitor_children(TaskProcess children[], size_t child_count, int options)
{
    for (size_t index = 0; index < child_count; ++index) {
        TaskProcess *child = &children[index];

        while (child->status == TASK_RUNNING) {
            int status;
            pid_t result = waitpid(child->pid, &status, options);

            if (result == 0) {
                break;
            }

            if (result == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("waitpid");
                child->status = TASK_WAIT_ERROR;
            } else if (WIFEXITED(status)) {
                int exit_code = WEXITSTATUS(status);

                if (exit_code == 0) {
                    child->status = TASK_COMPLETED;
                    printf("[COMPLETED] Task %d | PID: %ld | Exit Code: %d\n",
                           child->id, (long)child->pid, exit_code);
                } else {
                    child->status = TASK_FAILED;
                    printf("[FAILED] Task %d | PID: %ld | Exit Code: %d\n",
                           child->id, (long)child->pid, exit_code);
                }
            } else if (WIFSIGNALED(status)) {
                child->status = TASK_TERMINATED;
                printf("[TERMINATED] Task %d | PID: %ld | Signal: %d\n",
                       child->id, (long)child->pid, WTERMSIG(status));
            }
        }
    }
}

static void print_menu(void)
{
    puts("\n=== Mini OS Independent Task Demo ===");
    puts("1. Calculate sum from 1 to N");
    puts("2. Calculate factorial");
    puts("3. Count words in a text file");
    puts("0. Exit");
}

int main(void)
{
    TaskProcess children[MAX_CHILDREN];
    size_t child_count = 0;
    int next_task_id = 1;

    printf("Mini OS parent process started. PID: %ld\n", (long)getpid());

    for (;;) {
        TaskRequest task = {0};
        long menu_choice = 0;

        monitor_children(children, child_count, WNOHANG);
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
        if (child_count == MAX_CHILDREN) {
            puts("Child-process limit reached. Exit to clean up.");
            continue;
        }

        task.id = next_task_id;
        task.type = (TaskType)menu_choice;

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
        } else if (task.type == TASK_WORD_COUNT) {
            if (!read_file_path(task.file_path, sizeof(task.file_path))) {
                puts("Invalid file path.");
                continue;
            }
        } else {
            puts("Unknown menu option.");
            continue;
        }

        pid_t child_pid = create_child_for_task(&task);
        if (child_pid > 0) {
            children[child_count++] = (TaskProcess){task.id, child_pid, TASK_RUNNING};
            ++next_task_id;
        }
    }

    puts("Parent is collecting any remaining child processes.");
    monitor_children(children, child_count, 0);

    for (size_t index = 0; index < child_count; ++index) {
        if (children[index].status == TASK_WAIT_ERROR) {
            puts("Some child processes could not be monitored.");
            return EXIT_FAILURE;
        }
    }

    puts("All child processes have finished.");
    return EXIT_SUCCESS;
}
