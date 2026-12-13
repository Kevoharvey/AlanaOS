# Mini OS Task Manager

## Child Processes, Independent Tasks and IPC

This program demonstrates how the Mini OS creates a separate worker (child) process for every submitted task and exchanges task information with it using inter-process communication (IPC). The user selects a task from a menu, the parent process creates a worker using `fork()`, and the worker executes the selected task independently. The parent remains available to accept more tasks.

## How task information is exchanged

The parent and its workers communicate through pipes created with `pipe()`:

```text
               request pipe
  Parent ──── TaskRequest ───▶ Worker
         ◀─── TaskResult ────
               result pipe
```

1. For each task, the parent creates two pipes, a request pipe and a result pipe, and then calls `fork()`.
2. The parent writes a `TaskRequest` (task ID, type, and the number or file path) into the request pipe, then closes it.
3. The worker reads the `TaskRequest`, runs the task, and writes a `TaskResult` (task ID, worker PID, success flag, value, and a description or error) into the result pipe.
4. Each time the menu is shown, the parent collects finished workers with `waitpid()`, reads each one's `TaskResult` from its result pipe, and prints it.

Each process closes the pipe ends it does not use. Because of this, once a worker has exited nobody holds the write end of its result pipe, so the parent's `read()` never waits: it gets the result, or end of file if the worker was killed before sending one.

Pipes were chosen because the workers are created with `fork()` and inherit the pipes directly, the messages are small and fixed in size, the kernel frees a pipe when it is closed so nothing is left behind after a crash, and they work on both Linux and macOS. POSIX message queues (`mq_open`) are not available on macOS.

Every time the menu is shown, the parent also collects finished workers with `waitpid(..., WNOHANG)` and reports whether each one completed or failed. Finished children are therefore not left as zombie processes. On exit, the parent waits for any child that is still running.

## Repository files

| File | Purpose |
|---|---|
| `src/interactive_demo/child_process_tasks.c` | The C program. It displays the task menu, reads the user input, creates a worker process for each task, sends it the task through a request pipe, reads its result from the result pipe, collects finished workers, and waits for the rest before exiting. |
| `data/word_count_sample.txt` | A small input file used to test the Word Count task. Enter this path when selecting option 3. |
| `docs/expected_output.txt` | An example interactive session. PID values and message order may change between runs. |
| `docs/interactive_demo.md` | Explains the program, the purpose of every file, and how to compile and run it. |

## Available tasks

1. Calculate the sum from 1 to `N`.
2. Calculate the factorial of `N`.
3. Count the words in a text file.
4. Show the process list. A child runs the system `ps` command with `execvp()`, showing the PID, parent PID (PPID) and state of the parent and its children.

Each of tasks 1 to 3 runs inside its own worker process. The worker sends its result to the parent through the result pipe. Its exit code (`0` for success, `1` for failure) is still read with `waitpid()`. Task 4 does not use the pipes: its child replaces itself with `ps`.

## Compile on Linux

Run this command from the repository root.

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic src/interactive_demo/child_process_tasks.c -o child_process_tasks
```

## Run

```bash
./child_process_tasks
```

For the Word Count task, use:

```text
data/word_count_sample.txt
```

## Checking for zombies

To show that no zombie is left, start a task, then choose option 4. Every child's PPID matches the parent's PID, and no row has state `Z`. You can also check from a second terminal:

```bash
ps -o pid,ppid,stat,comm -C child_process_t
```
