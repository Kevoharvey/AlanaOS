# Mini OS Task Manager

## Child Processes and Independent Tasks

This program demonstrates how the Mini OS creates a separate child process for every submitted task. The user selects a task from a menu, the parent process creates a child using `fork()`, and the child executes the selected task independently. The parent remains available to accept more tasks.

## Repository files

| File | Purpose |
|---|---|
| `child_process_tasks.c` | The main C program. It displays the task menu, reads the user input, creates a child process for each task, executes the selected task, and waits for the children before exiting. |
| `word_count_sample.txt` | A small input file used to test the Word Count task. Enter this filename when selecting option 3. |
| `expected_output.txt` | An example of the terminal output after running a Sum task. PID values and message order may change between runs. |
| `README.md` | Explains the task requirements, the purpose of every file, and how to compile and run the program. |

## Available tasks

1. Calculate the sum from 1 to `N`.
2. Calculate the factorial of `N`.
3. Count the words in a text file.

Each selected task runs inside its own child process.

## Compile on Linux

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic child_process_tasks.c -o child_process_tasks
```

## Run

```bash
./child_process_tasks
```

For the Word Count task, use:

```text
word_count_sample.txt
```

## Current scope

The parent stores a task ID, PID, and execution status for each child. It checks for finished children with `waitpid()` between menu prompts and waits for any remaining children on exit. The terminal reports each task's exit code or the signal that terminated it.
