# Mini OS Task Manager

## Child Processes and Independent Tasks

This program demonstrates how the Mini OS creates a separate child process for every submitted task. The user selects a task from a menu, the parent process creates a child using `fork()`, and the child executes the selected task independently. The parent remains available to accept more tasks.

Every time the menu is shown, the parent collects finished children with `waitpid(..., WNOHANG)` and reports whether each one completed or failed. Finished children are therefore not left as zombie processes. On exit, the parent waits for any child that is still running.

## Repository files

| File | Purpose |
|---|---|
| `src/interactive_demo/child_process_tasks.c` | The C program. It displays the task menu, reads the user input, creates a child process for each task, collects finished children, and waits for the rest before exiting. |
| `data/word_count_sample.txt` | A small input file used to test the Word Count task. Enter this path when selecting option 3. |
| `docs/expected_output.txt` | An example interactive session. PID values and message order may change between runs. |
| `docs/interactive_demo.md` | Explains the program, the purpose of every file, and how to compile and run it. |

## Available tasks

1. Calculate the sum from 1 to `N`.
2. Calculate the factorial of `N`.
3. Count the words in a text file.
4. Show the process list. A child runs the system `ps` command with `execvp()`, showing the PID, parent PID (PPID) and state of the parent and its children.

Each selected task runs inside its own child process. The child's result becomes its exit code, which the parent reads with `waitpid()`.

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
