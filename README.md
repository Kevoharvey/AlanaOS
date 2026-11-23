# 🪨 AlanaOS — Mini OS Task Manager

AlanaOS is a command-line task manager written in C for the CSE233 Operating Systems course at Galala University. It demonstrates how a parent process creates child processes, lets them run independently, and collects their results or exit statuses.

The repository contains two runnable programs. The **batch task monitor** launches example commands and reports how each process ended. The **interactive task demo** accepts tasks from a menu and runs each one in a child process.

## Project files

| File | What it does |
| --- | --- |
| [`README.md`](README.md) | Provides the project overview, file guide, and instructions for running both programs. |
| [`main.c`](main.c) | Defines the batch tasks, keeps each child's process ID (PID) and execution status, and builds the final report from those records. |
| [`process_execution.c`](process_execution.c) | Implements `execute_task()`. It creates a child with `fork()` and runs the requested command in the child with `execvp()`. The parent receives the child PID. |
| [`include/process_execution.h`](include/process_execution.h) | Declares `execute_task()` so `main.c` can call it. |
| [`Mini-OS-Task-Manager/child_process_tasks.c`](Mini-OS-Task-Manager/child_process_tasks.c) | Implements the interactive menu and the sum, factorial, and word-count tasks. It also tracks each child's PID and reports how it finished. |
| [`Mini-OS-Task-Manager/word_count_sample.txt`](Mini-OS-Task-Manager/word_count_sample.txt) | Provides a 14-word sample for testing the word-count task. |
| [`Mini-OS-Task-Manager/expected_output.txt`](Mini-OS-Task-Manager/expected_output.txt) | Shows an example run of the sum task using `N = 100`. Process IDs and the order of parent and child messages can vary. |
| [`Mini-OS-Task-Manager/README.md`](Mini-OS-Task-Manager/README.md) | Documents the interactive demo and its sample files. |

## Build and run

Use a C11 compiler such as GCC or Clang on Linux or macOS. Start each set of commands from the repository root.

### Batch task monitor

```bash
cc -std=c11 -Wall -Wextra -Wpedantic -Iinclude main.c process_execution.c -o alanaos
./alanaos
```

The parent starts three commands and checks each child with `waitpid()` and `WNOHANG`, which lets it check a PID without blocking while the child is still running. The report should show **three finished tasks** with one success, one failure, and one termination by `SIGTERM`. The demo deliberately includes these outcomes, so `alanaos` returns exit code `1`. [Linux manual for `waitpid()`](https://man7.org/linux/man-pages/man2/wait.2.html)

### Interactive task demo

```bash
cd Mini-OS-Task-Manager
cc -std=c11 -Wall -Wextra -Wpedantic child_process_tasks.c -o child_process_tasks
./child_process_tasks
```

| Option | Task | Example input and result |
| --- | --- | --- |
| `1` | Sum the integers from `1` to a positive `N` | `100` gives `5050` |
| `2` | Calculate the factorial of an integer from `0` to `20` | `5` gives `120` |
| `3` | Count the words in a text file | `word_count_sample.txt` gives `14` |
| `0` | Exit the menu | The parent waits for all submitted children before exiting |

Each task runs in its own child process, so the parent can accept another task while earlier tasks are still running. The child prints its result to the terminal. [Linux manual for `fork()`](https://man7.org/linux/man-pages/man2/fork.2.html)

The parent checks for finished children between menu prompts and waits for any remaining children on exit. Each completion message shows the task ID, PID, and either the exit code or the signal. [Linux manual for `waitpid()`](https://man7.org/linux/man-pages/man2/wait.2.html)

## Process lifecycle

1. **Create.** The parent calls `fork()` to create a child with its own PID. [Linux manual for `fork()`](https://man7.org/linux/man-pages/man2/fork.2.html)
2. **Run.** In the batch monitor, `execvp()` replaces the child’s program with the requested command. In the interactive demo, the child calls the selected C function directly. [Linux manual for `execvp()`](https://man7.org/linux/man-pages/man3/exec.3.html)
3. **Collect.** The parent calls `waitpid()` to collect the child’s termination status and updates its task record to completed, failed, or terminated by a signal. [Linux manual for `waitpid()`](https://man7.org/linux/man-pages/man2/wait.2.html)
