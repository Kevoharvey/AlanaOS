# 📘 AlanaOS Code Documentation

This document explains what each file does, one block of code at a time.

---

## 📂 File Overview

| File | What it does |
| --- | --- |
| [`include/process_execution.h`](../include/process_execution.h) | Declares `execute_task()` for the Batch Monitor |
| [`src/batch_monitor/process_execution.c`](../src/batch_monitor/process_execution.c) | Creates a child process and runs a command in it |
| [`src/batch_monitor/main.c`](../src/batch_monitor/main.c) | Starts three tasks, monitors them, and prints a report |
| [`src/interactive_demo/child_process_tasks.c`](../src/interactive_demo/child_process_tasks.c) | Shows a menu and runs each chosen task in a child process |
| [`src/task_monitoring/task_monitoring.c`](../src/task_monitoring/task_monitoring.c) | Starts two children and prints the status of each |
| [`data/word_count_sample.txt`](../data/word_count_sample.txt) | Sample text for the word count task |
| [`docs/expected_output.txt`](expected_output.txt) | Example output of a sum task |
| [`docs/interactive_demo.md`](interactive_demo.md) | Guide to the interactive menu |
| [`README.md`](../README.md) | Setup and run instructions |

## 🔗 How the Files Connect

```text
Batch Monitor
    main.c  ──calls──▶  execute_task()  in process_execution.c
      │                        │
      └──── both include ──────┘
              process_execution.h

Interactive Menu
    child_process_tasks.c  (works on its own, can read word_count_sample.txt)

Task Monitor
    task_monitoring.c      (works on its own)
```

## 🧠 Key Terms

| Term | Meaning |
| --- | --- |
| **Process** | A program that is running |
| **PID** | Process ID, the number that identifies a process |
| **Parent / Child** | The process that creates another is the parent; the new one is the child |
| `fork()` | Creates a child process. It returns `0` in the child, the child's PID in the parent, and `-1` on failure |
| `execvp()` | Replaces the current process's program with another program |
| `waitpid()` | Lets a parent collect how a child ended |
| `_exit()` | Ends a process immediately, without writing out buffered text |
| **Exit code** | A number a process returns when it ends; `0` means success |
| **Signal** | A message sent to a process, for example `SIGTERM` asks it to stop |

---

## 1. `include/process_execution.h`

A header file. It tells other files that `execute_task()` exists.

### Include guard (lines 1–2)

```c
#ifndef PROCESS_EXECUTION_H
#define PROCESS_EXECUTION_H
```

If this header is included twice, the guard stops its contents from being read a second time.

### Type needed (line 4)

```c
#include <sys/types.h>
```

`sys/types.h` defines `pid_t`, the type used for process IDs.

### Function declaration (lines 6–8)

```c
pid_t execute_task(int task_id, char *args[]);

#endif
```

`execute_task()` takes a task number and a list of arguments, and returns the child's PID (or `-1` on failure). `#endif` closes the include guard.

---

## 2. `src/batch_monitor/process_execution.c`

Contains the function that creates one child process.

### Setup (lines 1–6)

```c
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <unistd.h>

#include "../../include/process_execution.h"
```

- `_POSIX_C_SOURCE` makes POSIX features available.
- `stdio.h` provides printing; `unistd.h` provides `fork()`, `execvp()`, `getpid()` and `_exit()`.
- The last line includes this program's own header.

### Create the child (lines 8–18)

```c
pid_t execute_task(int task_id, char *args[]) {

    // Flush parent output before fork copies the output buffer.
    fflush(stdout);

    pid_t pid = fork();

    if (pid < 0) {
        perror("[ERROR] Fork failed");
        return -1;
    }
```

- `fflush(stdout)` writes any waiting text first. Otherwise the child would get a copy of it and it could print twice.
- `fork()` creates the child.
- A negative result means no child was created, so the function prints the reason and returns `-1`.

### Code that runs in the child (lines 20–30)

```c
    if (pid == 0) {
        printf("[STARTED] Task %d | PID: %ld\n",
               task_id, (long) getpid());
        fflush(stdout);

        execvp(args[0], args);

        // execvp only returns if the program could not be started.
        perror("[ERROR] execvp failed");
        _exit(127);
    }
```

- Only the child sees `pid == 0`.
- It prints its task number and PID.
- `execvp()` replaces the child with the requested command. `args[0]` is the program name.
- If `execvp()` works, the lines after it never run. If it fails, the child prints an error and exits with code `127`.

### Return to the parent (lines 32–34)

```c
    // The parent gives the PID to main so it can monitor the child.
    return pid;
}
```

The parent returns the child's PID so it can monitor that child later.

---

## 3. `src/batch_monitor/main.c`

The main program of the Batch Monitor. It works in three steps: create, monitor, report.

### Setup (lines 1–11)

```c
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <errno.h>
#include <time.h>

#include "../../include/process_execution.h"

#define NUM_TASKS 3
```

- The headers provide printing, exit values, `waitpid()`, error numbers and `nanosleep()`.
- `process_execution.h` gives access to `execute_task()`.
- `NUM_TASKS` sets the number of tasks to `3`.

### The task list (lines 13–20)

```c
int main(void) {

    // Each task contains a program, its arguments, and a final NULL.
    char *tasks[NUM_TASKS][4] = {
        {"echo", "Task is executing successfully!", NULL},
        {"sh", "-c", "exit 1", NULL},
        {"sh", "-c", "kill -TERM $$", NULL}
    };
```

Each row is one command, ending with `NULL` to mark the end of the arguments.

| Task | What it does | Result |
| --- | --- | --- |
| 1 | Prints a message | Succeeds |
| 2 | Runs a shell that exits with `1` | Fails |
| 3 | Runs a shell that sends `SIGTERM` to itself (`$$` is its own PID) | Terminated |

### Tracking variables (lines 22–29)

```c
    pid_t pids[NUM_TASKS];
    int completed[NUM_TASKS] = {0};
    int started = 0;
    int finished = 0;
    int successful = 0;
    int failed = 0;
    int terminated = 0;
    int errors = 0;
```

- `pids` stores each child's PID.
- `completed` marks which children have been collected (`0` means not yet).
- The other variables are counters for the final report.

### Output setting and title (lines 31–36)

```c
    // Keep log messages visible even when output is redirected.
    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("========================================\n");
    printf("          Alana\n");
    printf("========================================\n");
```

`setvbuf()` makes output appear line by line, even when it is saved to a file. The three `printf()` calls print the title.

### Step 1: create the children (lines 38–51)

```c
    // STEP 1: CREATE CHILD PROCESSES
    printf("\n[INFO] Creating child processes...\n\n");

    for (int i = 0; i < NUM_TASKS; i++) {
        pid_t pid = execute_task(i + 1, tasks[i]);

        if (pid < 0) {
            errors++;
            break;
        }

        pids[i] = pid;
        started++;
    }
```

The loop calls `execute_task()` once per task. Task numbers start at `1`, so it passes `i + 1`. If a child cannot be created, the error is counted and the loop stops. Otherwise the PID is saved.

### Step 2: check each child (lines 53–66)

```c
    // STEP 2: MONITOR CHILD PROCESSES
    // Even if a fork failed, collect every child already started.
    int remaining = started;

    printf("\n[MONITOR] Parent is monitoring all processes...\n\n");

    while (remaining > 0) {
        for (int i = 0; i < started; i++) {
            if (completed[i] != 0) {
                continue;
            }

            int status;
            pid_t result = waitpid(pids[i], &status, WNOHANG);
```

- `remaining` is the number of children still to be collected.
- The `while` loop repeats until none are left. The `for` loop skips children already collected.
- `waitpid()` with `WNOHANG` returns immediately: the PID if the child has ended, `0` if it is still running, or `-1` on error.

### Read how the child ended (lines 68–92)

```c
            if (result > 0) {
                completed[i] = 1;
                remaining--;
                finished++;

                if (WIFEXITED(status)) {
                    int exit_code = WEXITSTATUS(status);

                    if (exit_code == 0) {
                        successful++;
                        printf("[COMPLETED] PID: %ld | Exit Code: %d\n",
                               (long) result, exit_code);
                    }
                    else {
                        failed++;
                        printf("[FAILED] PID: %ld | Exit Code: %d\n",
                               (long) result, exit_code);
                    }
                }
                else if (WIFSIGNALED(status)) {
                    terminated++;
                    printf("[TERMINATED] PID: %ld | Signal: %d\n",
                           (long) result, WTERMSIG(status));
                }
            }
```

- The child is marked as done and the counters are updated.
- `WIFEXITED` is true if the child ended normally. `WEXITSTATUS` then gives its exit code: `0` counts as successful, anything else as failed.
- `WIFSIGNALED` is true if a signal stopped the child. `WTERMSIG` gives the signal number.

### Handle errors (lines 93–103)

```c
            else if (result == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("[ERROR] waitpid failed");
                completed[i] = 1;
                remaining--;
                errors++;
            }
        }
```

`EINTR` means the call was interrupted, so the child is checked again on the next pass. Any other error is printed and counted, and the child is no longer checked.

### Short pause (lines 105–109)

```c
        if (remaining > 0) {
            struct timespec delay = {0, 200000000};
            nanosleep(&delay, NULL);
        }
    }
```

If children are still running, the parent sleeps for 200,000,000 nanoseconds (0.2 seconds) so it does not keep the processor busy.

### Step 3: final report (lines 111–131)

```c
    // STEP 3: FINAL REPORT
    printf("\n========================================\n");
    printf("             FINAL REPORT\n");
    printf("========================================\n");
    printf("Total Tasks       : %d\n", NUM_TASKS);
    printf("Started Tasks     : %d\n", started);
    printf("Finished Tasks    : %d\n", finished);
    printf("Successful Tasks  : %d\n", successful);
    printf("Failed Tasks      : %d\n", failed);
    printf("Terminated Tasks  : %d\n", terminated);

    if (errors == 0) {
        printf("Monitoring Status : Completed\n");
        printf("\n[MONITOR] All child processes have been collected.\n");
    }
    else {
        printf("Monitoring Status : Errors occurred\n");
        printf("\n[MONITOR] Some tasks could not be started or monitored.\n");
    }

    printf("========================================\n");
```

Prints all the counters. The status line says `Completed` if there were no errors in creating or monitoring the children, even if a task itself failed.

### Exit code (lines 133–138)

```c
    if (errors > 0 || failed > 0 || terminated > 0) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
```

The program returns failure if anything went wrong: an error, a failed task or a terminated task. Because of tasks 2 and 3, a normal run returns `1`.

---

## 4. `src/interactive_demo/child_process_tasks.c`

A menu program. Each chosen task runs in a new child process.

### File comment (lines 1–9)

```c
/*
 * File: child_process_tasks.c
 * Project: Mini OS Task Manager
 * Topic: Processes and System Calls
 * Task: Create child processes to execute independent tasks
 *
 * The parent displays a menu and creates one child process for every selected
 * task. The child independently performs Sum, Factorial, or Word Count.
 */
```

Describes the file and its purpose.

### Headers and limits (lines 11–23)

```c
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
```

- The headers provide character checks, error numbers, number limits, input and output, text functions and process functions.
- `MAX_CHILDREN`: at most 64 children per session.
- `INPUT_LENGTH`: the buffer size for typed numbers.
- `FILE_PATH_LENGTH`: the buffer size for a file path.

### Data types (lines 25–36)

```c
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
```

`TaskType` gives each task a name matching its menu number. `TaskRequest` groups everything about one task: its ID, type, number (for sum and factorial) and file path (for word count).

### `task_type_name()` (lines 38–50)

```c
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
```

Turns a task type into text for printing.

### `calculate_sum()` (lines 52–72)

```c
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
```

Adds the numbers from 1 to N. It rejects values below 1. Before each addition it checks that the total will not become too large for a `long long` (overflow).

### `calculate_factorial()` (lines 74–90)

```c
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
```

Multiplies the numbers from 2 to N. Only 0 to 20 is allowed, because 21 factorial is too large to store. The factorial of 0 or 1 is 1.

### `count_words()`: open the file (lines 92–103)

```c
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
```

Opens the file for reading and sets up the counters. If the file cannot be opened, it prints the reason.

### `count_words()`: count (lines 105–124)

```c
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
```

It reads one character at a time. A new word is counted when a non-space character follows a space (or starts the file). It then checks for a reading error, closes the file and prints the total.

### `execute_task()` (lines 126–143)

```c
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
```

This runs inside the child. It prints the child and parent PIDs, then calls the function for the chosen task. The return value becomes the child's exit code. This is a different function from the Batch Monitor's `execute_task()`.

### `read_long()` (lines 145–169)

```c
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
```

Reads a whole number safely.

- `fgets()` reads a line.
- `strtol()` converts it to a number, and `end` points to the text left over.
- Only spaces, tabs and newlines may follow the number.

| Return value | Meaning |
| --- | --- |
| `1` | Valid number |
| `0` | Invalid input |
| `-1` | End of input |

### `read_file_path()` (lines 171–180)

```c
static int read_file_path(char *destination, size_t destination_size)
{
    printf("Enter the text file path: ");
    if (fgets(destination, destination_size, stdin) == NULL) {
        return 0;
    }

    destination[strcspn(destination, "\n")] = '\0';
    return destination[0] != '\0';
}
```

Reads a file path and removes the newline at the end. It returns false if nothing was entered.

### `create_child_for_task()` (lines 182–202)

```c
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
```

- `fflush(NULL)` writes waiting output before `fork()`.
- The child runs the task, writes its output and ends with `_exit()`.
- The parent prints a message and returns the child's PID without waiting.

Parent and child run at the same time, so their messages can appear in any order.

### `wait_for_children()` (lines 204–216)

```c
static void wait_for_children(const pid_t child_pids[], size_t child_count)
{
    for (size_t index = 0; index < child_count; ++index) {
        int status = 0;

        while (waitpid(child_pids[index], &status, 0) < 0) {
            if (errno != EINTR) {
                perror("waitpid");
                break;
            }
        }
    }
}
```

Waits for every child, one at a time. If the wait is interrupted (`EINTR`), it tries again.

### `print_menu()` (lines 218–225)

```c
static void print_menu(void)
{
    puts("\n=== Mini OS Independent Task Demo ===");
    puts("1. Calculate sum from 1 to N");
    puts("2. Calculate factorial");
    puts("3. Count words in a text file");
    puts("0. Exit");
}
```

Prints the menu.

### `main()`: start (lines 227–233)

```c
int main(void)
{
    pid_t child_pids[MAX_CHILDREN];
    size_t child_count = 0;
    int next_task_id = 1;

    printf("Mini OS parent process started. PID: %ld\n", (long)getpid());
```

Creates the list of child PIDs and the counters, then prints the parent's PID.

### `main()`: read the choice (lines 235–255)

```c
    for (;;) {
        TaskRequest task = {0};
        long menu_choice = 0;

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
```

The loop shows the menu and reads a choice. It stops on `0` or end of input. It asks again after invalid input, and refuses new tasks once 64 children have been created.

### `main()`: collect task details (lines 257–278)

```c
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
```

Gives the task an ID, then asks for the input that task needs. Invalid input or an unknown option returns to the menu.

### `main()`: create the child (lines 280–285)

```c
        pid_t child_pid = create_child_for_task(&task);
        if (child_pid > 0) {
            child_pids[child_count++] = child_pid;
            ++next_task_id;
        }
    }
```

Creates the child and saves its PID. The task ID only increases when a child was created.

### `main()`: finish (lines 287–291)

```c
    printf("Parent is waiting for %zu child process(es).\n", child_count);
    wait_for_children(child_pids, child_count);
    puts("All child processes have finished.");
    return EXIT_SUCCESS;
}
```

After the loop, the parent waits for all children and then exits.

---

## 5. `src/task_monitoring/task_monitoring.c`

A small example that tracks the status of two child processes.

### Setup (lines 1–14)

```c
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#define TASK_COUNT 2

typedef struct {
    pid_t pid;
    const char *status;
} Task;
```

`TASK_COUNT` is `2`. The `Task` structure stores a child's PID and its status text.

### Variables (lines 16–21)

```c
int main(void)
{
    Task tasks[TASK_COUNT];
    int exit_codes[TASK_COUNT] = {EXIT_SUCCESS, EXIT_FAILURE};
    int started = 0;
    int monitor_result = EXIT_SUCCESS;
```

The first child is set to succeed and the second to fail. `monitor_result` is the program's own exit code.

### Create the children (lines 23–38)

```c
    for (int i = 0; i < TASK_COUNT; i++) {
        pid_t pid = fork();

        if (pid == -1) {
            perror("fork");
            monitor_result = EXIT_FAILURE;
            break;
        }
        if (pid == 0) {
            _exit(exit_codes[i]);
        }

        tasks[i] = (Task){pid, "Running"};
        started++;
        printf("Task %d | PID %ld | %s\n", i + 1, (long)pid, tasks[i].status);
    }
```

Each child exits immediately with its chosen code. The parent saves the PID, sets the status to `Running` and prints it. `Running` is a starting label; the program does not check whether the child is still running at that moment.

### Wait for each child (lines 40–49)

```c
    puts("\nFinal task statuses");

    for (int i = 0; i < started; i++) {
        int status;
        pid_t result;

        do {
            result = waitpid(tasks[i].pid, &status, 0);
        } while ((result == -1 && errno == EINTR) ||
                 (result > 0 && !WIFEXITED(status) && !WIFSIGNALED(status)));
```

`waitpid()` with `0` waits until the child ends. The `do while` loop repeats if the call is interrupted, or if the child has not exited or been stopped by a signal.

### Set the final status (lines 51–68)

```c
        if (result == -1) {
            perror("waitpid");
            tasks[i].status = "Wait error";
            monitor_result = EXIT_FAILURE;
        } else if (WIFSIGNALED(status)) {
            tasks[i].status = "Terminated by signal";
        } else if (WEXITSTATUS(status) == EXIT_SUCCESS) {
            tasks[i].status = "Completed";
        } else {
            tasks[i].status = "Failed";
        }

        printf("Task %d | PID %ld | %s\n",
               i + 1, (long)tasks[i].pid, tasks[i].status);
    }

    return monitor_result;
}
```

| Situation | Status |
| --- | --- |
| `waitpid()` failed | `Wait error` |
| A signal stopped the child | `Terminated by signal` |
| Exit code is success | `Completed` |
| Any other exit code | `Failed` |

A failed task does not make the program fail. Only a `fork()` or `waitpid()` error does.

---

## 6. Other Files

### `data/word_count_sample.txt`

```text
Operating systems create and manage processes.
Each independent task runs in a child process.
```

Two lines containing 14 words, used to test menu option `3`.

### `docs/expected_output.txt`

```text
Mini OS parent process started. PID: 4200

=== Mini OS Independent Task Demo ===
1. Calculate sum from 1 to N
2. Calculate factorial
3. Count words in a text file
0. Exit
Choose an option: 1
Enter a positive N: 100
Parent 4200 created child 4201 for task 1 (SUM).
Child 4201 started task 1 (SUM). Parent PID: 4200
Child 4201: sum from 1 to 100 = 5050

Note: PID values and the order of parent/child messages may differ because the
processes run independently.
```

An example run of the sum task with `N = 100`. It shows the start of a session only. PIDs and message order can differ.

### `docs/interactive_demo.md`

Describes the interactive menu: its files, available tasks, how to compile and run it, and what is planned for later.

### `README.md`

The front page of the repository: overview, features, setup, run commands, sample output and folder structure.

---

## ⚠️ Current Limitations

| Program | Limitation |
| --- | --- |
| Interactive Menu | Finished children are not collected until you exit, so they stay as "zombie" processes until then |
| Interactive Menu | The limit of 64 counts every child created in the session, including finished ones |
| Interactive Menu | A file path longer than 255 characters is cut off, and the rest is read as the next input |
| Interactive Menu | A very large menu number, such as `4294967297`, can be converted into a valid option |
| Interactive Menu | A number line longer than 511 characters is split, and the rest is read as the next input |
| Task Monitor | The exit code is success even when a task fails |
