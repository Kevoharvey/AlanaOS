# AlanaOS: Process Management Phase

## Overview

AlanaOS is a small task manager written in C for Linux. In this phase, a parent process creates child processes to run tasks. It identifies each process by its PID and collects every child when it ends, so no zombie processes are left behind.

The phase has three programs:

- **Batch Monitor** (`alanaos`): runs three commands in child processes and reports how each one ended.
- **Interactive Menu** (`child_process_tasks`): runs the task you pick from a menu in a new worker process, sending the task and receiving the result through pipes.
- **Task Monitor** (`task_monitoring`): starts two child processes and prints the final status of each.

## Project Files

| File | What it does |
| --- | --- |
| `include/process_execution.h` | Header that declares `execute_task()`, the function the Batch Monitor uses to start a task. |
| `src/batch_monitor/process_execution.c` | Defines `execute_task()`. It calls `fork()` to create a child, and the child prints its PID and parent PID, then runs the command with `execvp()`. |
| `src/batch_monitor/main.c` | Main program of the Batch Monitor. It starts three tasks, checks on them with `waitpid()`, and prints a final report (completed, failed, terminated). |
| `src/interactive_demo/child_process_tasks.c` | The Interactive Menu. Each chosen task (sum, factorial, word count, or process list) runs in its own child. Tasks and results travel between the parent and its workers through pipes. The parent reads results and collects finished children every time the menu is shown. |
| `src/task_monitoring/task_monitoring.c` | The Task Monitor. It creates two children, one that succeeds and one that fails, then waits for both and prints each status. |
| `data/word_count_sample.txt` | Sample text file (14 words) for the word count task. |
| `docs/code_documentation.md` | A block-by-block explanation of the source code. |
| `docs/interactive_demo.md` | A short guide to the Interactive Menu. |
| `docs/expected_output.txt` | Example output from an Interactive Menu session. |

## Role of Each Process

| Program | Parent process | Child processes |
| --- | --- | --- |
| Batch Monitor | Creates three children, checks every 0.2 seconds which have ended, and prints the report. | Each child runs one command with `execvp()`:<br>• `echo` succeeds<br>• `sh -c "exit 1"` fails<br>• `sh -c "kill -TERM $$"` is stopped by a signal |
| Interactive Menu | Shows the menu, creates a child for each task without waiting for it, and reports each child's exit code once it has finished. | Options 1–3 receive their task through a request pipe and send the result back through a shared result pipe; the exit code reports success or failure.<br>Option 4 runs `ps` with `execvp()` to show the process list. |
| Task Monitor | Creates two children, waits for each one, and prints its final status. | One child exits with code `0` (success) and the other with `1` (failure). |

## System Calls Used

| System call | Purpose in this project |
| --- | --- |
| `fork()` | Creates a child process for each task. |
| `execvp()` | Replaces the child's program with a command such as `echo`, `sh` or `ps`. The child keeps the same PID, so the parent can still track it. |
| `getpid()` | Lets each process print its own PID. |
| `getppid()` | Lets each child print its parent's PID. This matches the PID the parent printed, which shows the parent-child relationship. |
| `waitpid()` | Collects a finished child and reads its exit status, so the child does not stay a zombie. With `WNOHANG`, the parent checks without stopping. |
| `WIFEXITED`, `WEXITSTATUS` | Check that a child ended normally and read its exit code. |
| `WIFSIGNALED`, `WTERMSIG` | Check whether a signal stopped a child and read the signal number. |
| `_exit()` | Ends a child with an exit code that the parent reads with `waitpid()`. |

## Compiling on Linux

Install GCC if it is not already installed:

```bash
sudo apt install build-essential
```

From the project folder, compile each program:

```bash
gcc src/batch_monitor/main.c src/batch_monitor/process_execution.c -o alanaos
```

```bash
gcc src/interactive_demo/child_process_tasks.c -o child_process_tasks
```

```bash
gcc src/task_monitoring/task_monitoring.c -o task_monitoring
```

## Running

```bash
./alanaos
```

```bash
./child_process_tasks
```

```bash
./task_monitoring
```

**Notes**

- The Batch Monitor exits with code `1` on purpose, because one task fails and one is terminated.
- In the Interactive Menu, enter `data/word_count_sample.txt` for option 3.
- In the Interactive Menu, option 4 shows each process's PID, parent PID (PPID) and state. No process should have state `Z` (zombie).
- PIDs and the order of some output lines change from run to run.
