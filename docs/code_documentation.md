# 📘 AlanaOS Code Documentation

This document explains what each file does, one block of code at a time.

---

## 📂 File Overview

| File | What it does |
| --- | --- |
| [`include/process_execution.h`](../include/process_execution.h) | Declares `execute_task()` for the Batch Monitor |
| [`src/batch_monitor/process_execution.c`](../src/batch_monitor/process_execution.c) | Creates a child process and runs a command in it with `execvp()` |
| [`src/batch_monitor/main.c`](../src/batch_monitor/main.c) | Starts three tasks, monitors them, and prints a report |
| [`src/interactive_demo/child_process_tasks.c`](../src/interactive_demo/child_process_tasks.c) | Shows a menu, sends each chosen task to a worker process through a pipe, receives the result through a second pipe, and collects every finished worker |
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
        parent ──request pipe──▶ worker
        parent ◀──result pipe──  worker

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
| **IPC** | Inter-process communication: ways for separate processes to exchange data |
| **File descriptor** | A small number a process uses to refer to an open file or pipe end |
| `pipe()` | Creates a one-way channel and returns two file descriptors: `[0]` to read and `[1]` to write. A child made by `fork()` inherits both |
| `PIPE_BUF` | The largest write to a pipe that is guaranteed to be atomic: never split or mixed with another process's write |
| `O_NONBLOCK` | A file flag: `read()` returns at once with `EAGAIN` instead of waiting when no data is ready |
| `FD_CLOEXEC` | Close-on-exec: the file descriptor is closed automatically when the process runs `execvp()` |
| `SIGPIPE` | The signal sent to a process that writes to a pipe nobody can read from any more |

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

A menu program. Each chosen task runs in a new worker (child) process. Task information travels between the parent and its workers through pipes, which is a form of inter-process communication (IPC). The parent also collects every finished worker, so no zombies are left while the menu is open.

### How the pipes are arranged

```text
               request pipe (one per worker)
  Parent ──── TaskRequest ───▶ Worker
         ◀─── TaskResult ────  (one result pipe shared by all workers)
```

| Pipe | Created | Written by | Read by | Closed |
| --- | --- | --- | --- | --- |
| Request pipe | Once per task, just before `fork()` | Parent | That worker only | Parent closes its write end right after sending; the worker closes its read end after reading |
| Result pipe | Once, when the program starts | Every worker | Parent | At program exit |

A pipe has a read end and a write end. After `fork()`, both processes hold both ends, so each closes the end it does not use. If a writer's end stayed open in the wrong process, a reader could wait forever for data that never comes.

### File comment (lines 1–19)

The comment states the task and draws the two pipes, so a reader sees the design before the code.

### Headers and limits (lines 21–42)

```c
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
...
#define MAX_CHILDREN 64
#define INPUT_LENGTH 512
#define FILE_PATH_LENGTH 256
#define RESULT_MESSAGE_LENGTH 192

/* Linux and macOS both hold at least this many bytes in a pipe. */
#define MIN_PIPE_CAPACITY 16384
```

- `fcntl.h` provides `fcntl()`, used to make the result pipe non-blocking and close-on-exec.
- `limits.h` provides `PIPE_BUF`, the largest write the system guarantees is atomic.
- `signal.h` provides `signal()`, used to ignore `SIGPIPE`.
- `unistd.h` (also included) provides `pipe()`, `read()`, `write()` and `close()`.
- `MIN_PIPE_CAPACITY` is how much data a pipe can hold on Linux and macOS before a writer has to wait.

### Messages (lines 44–67)

```c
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
```

- `TaskRequest` is the task the parent sends: its ID, its type, and the number or file path it needs.
- `TaskResult` is what a worker sends back: which task and worker it came from, whether it worked, the computed value, and a short text. On success the text says what was computed (`sum from 1 to 100`). On failure it says why (`factorial input must be between 0 and 20.`).
- Both have a fixed size, so each message is sent and received as one `write()` and one `read()` of `sizeof` bytes.

Before IPC, the result could only come back as the exit code, which holds 0 to 255. A value such as `20! = 2432902008176640000` could not fit, so the pipe is what lets the parent receive the real answer.

### Size checks (lines 69–82)

```c
_Static_assert(sizeof(TaskResult) <= PIPE_BUF,
               "TaskResult must fit in one atomic pipe write");

_Static_assert(sizeof(TaskResult) * MAX_CHILDREN <= MIN_PIPE_CAPACITY,
               "results of all workers must fit in the result pipe");
```

`_Static_assert` stops the build if the condition is false.

- **Atomic writes.** All workers write to the same result pipe. POSIX guarantees that a write of at most `PIPE_BUF` bytes (512 on macOS, 4096 on Linux) is never split or mixed with another process's write. `TaskResult` is 216 bytes, so two workers' results can never be interleaved.
- **No deadlock at exit.** When the program exits, the parent waits for running workers before reading their results. If the pipe were full, a worker would block in `write()` and never exit, and the parent would wait forever. 64 results of 216 bytes fit in 16 KiB, so this cannot happen.

### `ChildRecord` and `task_type_name()` (lines 84–105)

`ChildRecord` is what the parent remembers about a worker it has not collected yet: its PID, task ID and task type. `task_type_name()` turns a `TaskType` into text such as `"SUM"` for printing.

### `write_all()` (lines 107–126)

```c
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
```

`write()` may write fewer bytes than asked, or be interrupted by a signal (`EINTR`). This loop keeps writing until the whole message is sent, and returns `-1` on a real error.

### `read_all()` (lines 128–153)

```c
static int read_all(int fd, void *data, size_t size)
{
    char *bytes = data;
    size_t total = 0;

    while (total < size) {
        ssize_t received = read(fd, bytes + total, size - total);

        if (received == 0) {
            return 0;
        }
        ...
        total += (size_t)received;
    }

    return 1;
}
```

The reading partner of `write_all()`. It reads until a whole message has arrived. `read()` returning `0` means end of file: every write end of the pipe was closed before the message was complete.

### The task functions (lines 155–234)

`calculate_sum()`, `calculate_factorial()` and `count_words()` each take a `TaskResult *` and fill it in instead of printing:

```c
    result->succeeded = 1;
    result->value = sum;
    snprintf(result->message, sizeof(result->message),
             "sum from 1 to %ld", number);
```

- On success they set `succeeded`, `value` and a description.
- On failure they leave `succeeded` at `0` and put the reason in `message`. Examples: `N` less than 1, a sum that would overflow, a factorial input outside 0 to 20, or a file that cannot be opened (the reason comes from `strerror(errno)`).
- `snprintf()` never writes past the end of `message`. The `%.120s` and `%.150s` formats shorten a long file path so the text always fits.

### `execute_task()` (lines 236–259)

```c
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
    ...
```

Clears the result, records which task and worker it belongs to, and calls the right task function.

### `run_worker()` (lines 261–291)

```c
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
           ...);

    execute_task(&task, &result);

    if (write_all(result_fd, &result, sizeof(result)) != 0) {
        perror("Worker: cannot write to the result pipe");
        _exit(EXIT_FAILURE);
    }
    close(result_fd);

    fflush(NULL);
    _exit(result.succeeded ? EXIT_SUCCESS : EXIT_FAILURE);
}
```

Everything a worker does after `fork()`:

1. Waits on its request pipe until the parent's `TaskRequest` arrives, then closes that pipe.
2. Runs the task.
3. Sends the `TaskResult` through the shared result pipe.
4. Exits with `0` if the task worked and `1` if it failed, so the exit code still matches the result.

### Input helpers (lines 293–354)

`read_line()`, `read_long()` and `read_file_path()` read and check what the user types. They have not changed:

- `read_line()` reads one line and discards the rest of a line that is too long.
- `read_long()` accepts only a whole number, optionally followed by spaces.
- `read_file_path()` rejects an empty path.

### `report_task_result()` (lines 356–368)

Prints a result the parent received, for example:

```text
Parent 4200 received from worker 4201 through the result pipe (task 1, SUM): sum from 1 to 100 = 5050
Parent 4200 received from worker 4203 through the result pipe (task 3, FACTORIAL): FAILED, factorial input must be between 0 and 20.
```

### `receive_results()` (lines 370–398)

```c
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
        ...
        return;
    }
}
```

Reads and prints every result waiting in the result pipe. The read end is non-blocking (see `create_result_pipe()`), so when the pipe is empty `read()` fails at once with `EAGAIN` instead of waiting. The menu never freezes while workers are still running.

Every worker writes one whole `TaskResult` atomically, so each `read()` of `sizeof(result)` bytes returns exactly one message.

### `report_child_exit()` and `collect_children()` (lines 400–450)

These have not changed. `collect_children()` calls `waitpid()` for every worker in the list:

- With `WNOHANG` it only collects workers that have already ended. This is used while the menu is running.
- With `0` it waits for all of them. This is used at exit.

`report_child_exit()` prints how each worker ended: its exit code, or the signal that stopped it.

### `check_workers()` (lines 452–463)

```c
static void check_workers(ChildRecord children[], size_t *child_count,
                          int result_fd, int options)
{
    receive_results(result_fd);
    collect_children(children, child_count, options);
    receive_results(result_fd);
}
```

Combines the two jobs. Results are read before and after collecting. A worker writes its result before it exits, so once `waitpid()` has collected a worker, its result is certainly in the pipe and the second read picks it up.

### `create_child_for_task()` (lines 465–511)

```c
    int request_pipe[2];

    if (pipe(request_pipe) < 0) {
        perror("pipe");
        return -1;
    }

    fflush(NULL);
    pid_t child_pid = fork();
    ...
    if (child_pid == 0) {
        close(request_pipe[1]); /* The worker only reads requests. */
        close(result_pipe[0]);  /* The worker only writes results. */
        run_worker(request_pipe[0], result_pipe[1]);
    }

    close(request_pipe[0]); /* The parent only writes requests. */
    ...
    if (write_all(request_pipe[1], task, sizeof(*task)) != 0) {
        perror("Parent: cannot write to the request pipe");
    } else {
        printf("Parent %ld sent task %d to worker %ld through the request pipe.\n", ...);
    }

    /* Closing the write end now means later workers do not inherit it. */
    close(request_pipe[1]);
    return child_pid;
```

- `pipe()` creates a new request pipe. `request_pipe[0]` is the read end and `request_pipe[1]` the write end.
- After `fork()`, the worker closes the ends it does not use and runs `run_worker()`, which never returns.
- The parent closes the request read end, sends the `TaskRequest`, and closes the write end. Because it is closed before the next `fork()`, a later worker never holds another worker's request pipe.

### `show_process_list()` (lines 513–573)

Menu option 4. It works as before: a child replaces itself with `ps` using `execvp()`, and the parent waits for it. Two lines changed:

- It first calls `check_workers()`, so finished workers are collected and their results printed before the table is shown.
- Before `execvp()`, the child calls `signal(SIGPIPE, SIG_DFL)`. An ignored signal stays ignored after `exec`, so this gives `ps` the normal behaviour back.

`ps` sends no message, so it does not use a pipe. The result pipe is marked close-on-exec, so `ps` does not inherit it.

### `create_result_pipe()` (lines 575–599)

```c
    if (pipe(result_pipe) < 0) {
        perror("pipe");
        return -1;
    }

    int read_flags = fcntl(result_pipe[0], F_GETFL);
    if (read_flags < 0
        || fcntl(result_pipe[0], F_SETFL, read_flags | O_NONBLOCK) < 0
        || fcntl(result_pipe[0], F_SETFD, FD_CLOEXEC) < 0
        || fcntl(result_pipe[1], F_SETFD, FD_CLOEXEC) < 0) {
        ...
```

Creates the shared result pipe once:

- `O_NONBLOCK` on the read end lets `receive_results()` check for results without waiting.
- `FD_CLOEXEC` on both ends means a program started with `execvp()` (here `ps`) does not inherit them. Workers made by `fork()` alone still have them.

### `main()`: start (lines 611–633)

```c
    setvbuf(stdout, NULL, _IOLBF, 0);

    signal(SIGPIPE, SIG_IGN);

    if (create_result_pipe(result_pipe) < 0) {
        return EXIT_FAILURE;
    }
```

- Output is printed line by line.
- `SIGPIPE` is ignored. If a worker ended before reading its request, writing to its pipe would otherwise raise `SIGPIPE` and stop the parent. With it ignored, `write()` fails with `EPIPE` and the parent prints an error instead.
- The result pipe is created before any worker, so every worker inherits it.

### `main()`: read results, collect, and read the choice (lines 635–658)

At the top of every loop, `check_workers(..., WNOHANG)` prints any results that have arrived and collects finished workers, so none stays a zombie. The parent then shows the menu and reads a choice. It stops on `0` or end of input, asks again after invalid input, and rejects any number outside 1 to 4.

### `main()`: process list and running limit (lines 660–672)

Gives the task an ID. Option 4 shows the process table straight away. For the other tasks, the parent refuses a new one if 64 workers are already running.

### `main()`: collect task details (lines 674–687)

Asks for the input the chosen task needs and stores it in the `TaskRequest`. Invalid input returns to the menu.

### `main()`: create the worker (lines 689–699)

```c
        pid_t child_pid = create_child_for_task(&task, result_pipe);
        if (child_pid > 0) {
            children[child_count++] = (ChildRecord){child_pid, task.id, task.type};
            ++next_task_id;

            struct timespec pause = {0, 100000000};
            nanosleep(&pause, NULL);
        }
```

Creates the worker, which receives its task through the request pipe, and saves a record of it. The parent pauses for 0.1 seconds. A quick task finishes in that time, so its result and its `collected` line print before the menu comes back. A long task keeps running, and its result is read on a later menu round.

### `main()`: finish (lines 701–707)

```c
    printf("Parent is waiting for %zu running worker process(es).\n", child_count);
    check_workers(children, &child_count, result_pipe[0], 0);
    close(result_pipe[0]);
    close(result_pipe[1]);
    puts("All worker processes have finished and been collected.");
    return EXIT_SUCCESS;
```

The parent waits for every worker still running, prints their results, closes the result pipe, and exits. No worker is left behind.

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
