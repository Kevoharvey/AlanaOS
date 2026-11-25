# 📘 AlanaOS Code Documentation

This document explains what each file does, one block of code at a time.

---

## 📂 File Overview

| File | What it does |
| --- | --- |
| [`include/process_execution.h`](../include/process_execution.h) | Declares `execute_task()` for the Batch Monitor |
| [`src/batch_monitor/process_execution.c`](../src/batch_monitor/process_execution.c) | Creates a child process and runs a command in it with `execvp()` |
| [`src/batch_monitor/main.c`](../src/batch_monitor/main.c) | Starts three tasks, monitors them, and prints a report |
| [`src/interactive_demo/child_process_tasks.c`](../src/interactive_demo/child_process_tasks.c) | Shows a menu, runs each chosen task in a child process, and collects every finished child |
| [`src/task_monitoring/task_monitoring.c`](../src/task_monitoring/task_monitoring.c) | Starts two children and prints the status of each |
| [`data/word_count_sample.txt`](../data/word_count_sample.txt) | Sample text for the word count task |
| [`docs/expected_output.txt`](expected_output.txt) | Example output of an interactive session |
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
| **PPID** | Parent process ID, the PID of the process that created this one |
| **Parent / Child** | The process that creates another is the parent; the new one is the child |
| **Zombie** | A child that has ended but whose parent has not yet collected it with `wait()`/`waitpid()`. It shows as state `Z` in `ps` |
| `fork()` | Creates a child process. It returns `0` in the child, the child's PID in the parent, and `-1` on failure |
| `execvp()` | Replaces the current process's program with another program, searching `PATH` for it |
| `getpid()` / `getppid()` | Return the PID of the calling process and of its parent |
| `waitpid()` | Lets a parent collect how a child ended, which also removes the zombie |
| `WNOHANG` | A `waitpid()` option: return at once with `0` if the child is still running, instead of waiting |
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

Contains the function that creates one child process and runs a command in it.

### Setup (lines 1–6)

```c
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <unistd.h>

#include "../../include/process_execution.h"
```

- `_POSIX_C_SOURCE` makes POSIX features available.
- `stdio.h` provides printing; `unistd.h` provides `fork()`, `execvp()`, `getpid()`, `getppid()` and `_exit()`.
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
### Code that runs in the child (lines 20–31)

```c
    if (pid == 0) {
        // getpid() is this child's ID; getppid() is the parent that forked it.
        printf("[STARTED] Task %d | PID: %ld | Parent PID: %ld\n",
               task_id, (long) getpid(), (long) getppid());
        fflush(stdout);

        execvp(args[0], args);

        // execvp only returns if the program could not be started.
        perror("[ERROR] execvp failed");
        _exit(127);
    }
```

- Only the child sees `pid == 0`.
- It prints its task number, its own PID from `getpid()`, and its parent's PID from `getppid()`. The parent PID matches the Monitor PID the parent printed at startup, which shows the parent-child relationship.
- `execvp()` replaces the child with the requested command. `args[0]` is the program name, and `PATH` is searched for it. The PID stays the same, so the parent keeps monitoring the same process.
- If `execvp()` works, the lines after it never run. If it fails, the child prints an error and exits with code `127`, the usual shell code for "command not found".
### Return to the parent (lines 33–35)

```c
    // The parent gives the PID to main so it can monitor the child.
    return pid;
}
```

The parent returns the child's PID so it can monitor that child later.

---

## 3. `src/batch_monitor/main.c`

The main program of the Batch Monitor. It works in three steps: create, monitor, report.

### Setup (lines 1–12)

```c
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>

#include "../../include/process_execution.h"

#define NUM_TASKS 3
```

- The headers provide printing, exit values, `waitpid()`, error numbers, `nanosleep()`, and `getpid()`/`getppid()`.
- `process_execution.h` gives access to `execute_task()`.
- `NUM_TASKS` sets the number of tasks to `3`.
### The task list (lines 14–21)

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
### Tracking variables (lines 23–30)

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
### Output setting, title, and parent identity (lines 32–39)

```c
    // Keep log messages visible even when output is redirected.
    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("========================================\n");
    printf("          Alana\n");
    printf("========================================\n");
    printf("\n[PARENT] Monitor PID: %ld | Parent PID (shell): %ld\n",
           (long) getpid(), (long) getppid());
```

`setvbuf()` makes output appear line by line, even when it is saved to a file. The title is printed, then the parent prints its own PID (`getpid()`) and the PID of the shell that started it (`getppid()`). Every child later prints this same number as its Parent PID.
### Step 1: create the children (lines 41–54)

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
### Step 2: check each child (lines 56–70)

```c
    // STEP 2: MONITOR CHILD PROCESSES
    // Even if a fork failed, collect every child already started.
    int remaining = started;

    printf("\n[MONITOR] Parent %ld is monitoring %d child process(es)...\n\n",
           (long) getpid(), started);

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
- `waitpid()` with `WNOHANG` returns immediately: the PID if the child has ended, `0` if it is still running, or `-1` on error. Every child is eventually collected, so none is left as a zombie.
### Read how the child ended (lines 72–96)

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
### Handle errors (lines 97–107)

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
### Short pause (lines 109–113)

```c
        if (remaining > 0) {
            struct timespec delay = {0, 200000000};
            nanosleep(&delay, NULL);
        }
    }
```

If children are still running, the parent sleeps for 200,000,000 nanoseconds (0.2 seconds) so it does not keep the processor busy.
### Step 3: final report (lines 115–136)

```c
    // STEP 3: FINAL REPORT
    printf("\n========================================\n");
    printf("             FINAL REPORT\n");
    printf("========================================\n");
    printf("Parent PID        : %ld\n", (long) getpid());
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

Prints the parent's PID and all the counters. The status line says `Completed` if there were no errors in creating or monitoring the children, even if a task itself failed.
### Exit code (lines 138–143)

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

A menu program. Each chosen task runs in a new child process. The parent collects every finished child, so no zombies are left while the menu is open.

### File comment (lines 1–12)

```c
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
```

Describes the file and its purpose.
### Headers and limits (lines 14–29)

```c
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
```

- `_POSIX_C_SOURCE` makes POSIX features such as `fork()` and `waitpid()` available when compiling with `-std=c11`.
- The headers provide character checks, error numbers, number limits, input and output, text functions, process functions and `nanosleep()`.
- `MAX_CHILDREN`: at most 64 children can be running at the same time.
- `INPUT_LENGTH`: the buffer size for typed numbers.
- `FILE_PATH_LENGTH`: the buffer size for a file path.
### Data types (lines 31–50)

```c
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
```

- `TaskType` gives each task a name matching its menu number.
- `TaskRequest` groups everything about one task: its ID, type, number (for sum and factorial) and file path (for word count).
- `ChildRecord` is what the parent remembers about a child that is still running: its PID, task ID and type. A record is removed once the child is collected.
### `task_type_name()` (lines 52–66)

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
    case TASK_PROCESS_LIST:
        return "PROCESS_LIST";
    default:
        return "UNKNOWN";
    }
}
```

Turns a task type into text for printing.
### `calculate_sum()` (lines 68–88)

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
### `calculate_factorial()` (lines 90–106)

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
### `count_words()`: open the file (lines 108–119)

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
### `count_words()`: count (lines 121–140)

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
### `execute_task()` (lines 142–159)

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

This runs inside the child. It prints the child's PID (`getpid()`) and its parent's PID (`getppid()`), then calls the function for the chosen task. The return value becomes the child's exit code, which the parent reads later with `waitpid()`. This is a different function from the Batch Monitor's `execute_task()`.
### `read_line()` (lines 161–185)

```c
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
```

Reads one whole line of input.

- `fgets()` reads up to the size of the buffer, and the newline is removed.
- If there is no newline, the line was too long. The rest of it is read and thrown away, so it is not taken as the answer to the next prompt.

| Return value | Meaning |
| --- | --- |
| `1` | A line was read |
| `0` | The line was too long |
| `-1` | End of input |
### `read_long()` (lines 187–212)

```c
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
```

Reads a whole number safely.

- `read_line()` reads the line.
- `strtol()` converts it to a number, and `end` points to the text left over.
- Only spaces and tabs may follow the number.

| Return value | Meaning |
| --- | --- |
| `1` | Valid number |
| `0` | Invalid input |
| `-1` | End of input |
### `read_file_path()` (lines 214–222)

```c
static int read_file_path(char *destination, size_t destination_size)
{
    printf("Enter the text file path: ");
    if (read_line(destination, destination_size) != 1) {
        return 0;
    }

    return destination[0] != '\0';
}
```

Reads a file path. It returns false if nothing was entered or the path was too long.
### `report_child_exit()` (lines 224–240)

```c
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
```

Prints how a collected child ended, using the status that `waitpid()` filled in.

- `WIFEXITED` and `WEXITSTATUS`: the child ended normally. Exit code `0` is reported as `COMPLETED`, anything else as `FAILED`.
- `WIFSIGNALED` and `WTERMSIG`: a signal stopped the child, reported as `TERMINATED`.
### `collect_children()` (lines 242–274)

```c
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
```

Collects children with `waitpid()` and removes them from the list.

| `options` | Used | Behaviour |
| --- | --- | --- |
| `WNOHANG` | Every time the menu is shown | Collects only children that have already ended. `waitpid()` returns `0` for a child that is still running, and that child is checked again next time. The menu never waits. |
| `0` | When the program exits, and for the `ps` child | Waits until each child ends. |

If the wait is interrupted (`EINTR`), it tries again. A collected child is removed by moving the last record into its place, so the list only holds children that are still running.

Because finished children are collected every time the menu comes back, none of them stays a zombie while the program runs.
### `create_child_for_task()` (lines 276–296)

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
- The child runs the task, writes its output and ends with `_exit()`, passing the task's result as its exit code.
- The parent prints a message and returns the child's PID without waiting.

Parent and child run at the same time, so their messages can appear in any order.
### `show_process_list()` (lines 298–354)

```c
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
```

Menu option 4. It shows the process table with `fork()`, `execvp()` and `waitpid()` working together.

1. It first collects any finished children with `WNOHANG`.
2. `fork()` creates a child.
3. The child builds a comma-separated list of PIDs: its parent (`getppid()`), itself (`getpid()`), and every task child still running.
4. The child replaces itself with the system `ps` program using `execvp()`. `ps -o pid,ppid,stat,comm -p <list>` prints the PID, parent PID, state and name of each listed process.
5. If `execvp()` fails, the child prints an error and exits with `127`.
6. The parent waits for this child (`options` = `0`), so the table is printed before the menu comes back, and then reports its exit status.

In the table, the PPID of every child equals the parent's PID, and no row has state `Z` (zombie).
### `print_menu()` (lines 356–364)

```c
static void print_menu(void)
{
    puts("\n=== Mini OS Independent Task Demo ===");
    puts("1. Calculate sum from 1 to N");
    puts("2. Calculate factorial");
    puts("3. Count words in a text file");
    puts("4. Show process list (runs 'ps' with execvp)");
    puts("0. Exit");
}
```

Prints the menu.
### `main()`: start (lines 366–376)

```c
int main(void)
{
    ChildRecord children[MAX_CHILDREN];
    size_t child_count = 0;
    int next_task_id = 1;

    /* Print each line as soon as it is written, even when output is piped. */
    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("Mini OS parent process started. PID: %ld | Parent PID (shell): %ld\n",
           (long)getpid(), (long)getppid());
```

Creates the list of running children and the task counter. `setvbuf()` prints each line as soon as it is written. The parent then prints its own PID and the PID of the shell that started it.
### `main()`: collect and read the choice (lines 378–401)

```c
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
```

At the top of every loop the parent collects finished children with `WNOHANG`, so they do not stay as zombies. It then shows the menu and reads a choice. It stops on `0` or end of input, asks again after invalid input, and rejects any number outside 1 to 4 before turning it into a `TaskType`.
### `main()`: process list and running limit (lines 403–415)

```c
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
```

Gives the task an ID. Option 4 shows the process table straight away. For the other tasks, the parent refuses a new one if 64 children are already running.
### `main()`: collect task details (lines 417–430)

```c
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
```

Asks for the input the chosen task needs. Invalid input returns to the menu.
### `main()`: create the child (lines 432–442)

```c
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
```

Creates the child and saves a record of it. The task ID only increases when a child was created.

The parent then pauses for 0.1 seconds with `nanosleep()`. A quick task such as a small sum finishes in that time, so its result and its `collected` line are printed before the menu comes back. A long task keeps running in the background, because the parent does not wait for it.
### `main()`: finish (lines 444–448)

```c
    printf("Parent is waiting for %zu running child process(es).\n", child_count);
    collect_children(children, &child_count, 0);
    puts("All child processes have finished and been collected.");
    return EXIT_SUCCESS;
}
```

After the loop, the parent waits for every child still running and reports how each one ended, then exits. No child is left behind.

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
### Variables and parent identity (lines 16–26)

```c
int main(void)
{
    Task tasks[TASK_COUNT];
    int exit_codes[TASK_COUNT] = {EXIT_SUCCESS, EXIT_FAILURE};
    int started = 0;
    int monitor_result = EXIT_SUCCESS;

    // Keep the order of parent and child lines readable when redirected.
    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("Monitor parent PID %ld\n\n", (long)getpid());
```

The first child is set to succeed and the second to fail. `monitor_result` is the program's own exit code. `setvbuf()` prints each line as soon as it is written, and the parent prints its own PID.
### Create the children (lines 28–48)

```c
    for (int i = 0; i < TASK_COUNT; i++) {
        pid_t pid = fork();

        if (pid == -1) {
            perror("fork");
            monitor_result = EXIT_FAILURE;
            break;
        }
        if (pid == 0) {
            // The child identifies itself and the parent that created it.
            printf("Task %d | child PID %ld | parent PID %ld | exiting with code %d\n",
                   i + 1, (long)getpid(), (long)getppid(), exit_codes[i]);
            fflush(stdout);
            _exit(exit_codes[i]);
        }

        tasks[i] = (Task){pid, "Running"};
        started++;
        printf("Task %d | PID %ld | %s (created by parent %ld)\n",
               i + 1, (long)pid, tasks[i].status, (long)getpid());
    }
```

- Each child prints its own PID (`getpid()`) and its parent's PID (`getppid()`), then exits immediately with its chosen code.
- The parent saves the PID, sets the status to `Running` and prints it with its own PID. `Running` is a starting label; the program does not check whether the child is still running at that moment.
### Wait for each child (lines 50–59)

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
### Set the final status (lines 61–81)

```c
        if (result == -1) {
            perror("waitpid");
            tasks[i].status = "Wait error";
            monitor_result = EXIT_FAILURE;
            printf("Task %d | PID %ld | %s\n",
                   i + 1, (long)tasks[i].pid, tasks[i].status);
        } else if (WIFSIGNALED(status)) {
            tasks[i].status = "Terminated by signal";
            printf("Task %d | PID %ld | %s %d\n",
                   i + 1, (long)tasks[i].pid, tasks[i].status,
                   WTERMSIG(status));
        } else {
            int exit_code = WEXITSTATUS(status);
            tasks[i].status = exit_code == EXIT_SUCCESS ? "Completed" : "Failed";
            printf("Task %d | PID %ld | %s (exit code %d)\n",
                   i + 1, (long)tasks[i].pid, tasks[i].status, exit_code);
        }
    }

    return monitor_result;
}
```

| Situation | Status |
| --- | --- |
| `waitpid()` failed | `Wait error` |
| A signal stopped the child | `Terminated by signal`, with the signal number |
| Exit code is success | `Completed`, with the exit code |
| Any other exit code | `Failed`, with the exit code |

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

An example interactive session: a sum task, the process list, and exit. PIDs and message order can differ between runs.

### `docs/interactive_demo.md`

Describes the interactive menu: its files, available tasks, and how to compile and run it.

### `README.md`

The front page of the repository: overview, process roles, system calls, setup, run commands and sample output.

---

## ⚠️ Current Limitations

| Program | Limitation |
| --- | --- |
| Interactive Menu | A child is collected the next time the menu is shown, so for a moment after it ends it is a zombie. This is normal: every child is a zombie between ending and being collected |
| Interactive Menu | A very large N for the sum task makes the child loop for a long time before it detects overflow |
| Task Monitor | The exit code is success even when a task fails |
