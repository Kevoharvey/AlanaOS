# Mini OS Task Manager

## Child Processes and Independent Tasks

This program demonstrates how the Mini OS creates a separate child process for every submitted task. The user selects a task from a menu, the parent process creates a child using `fork()`, and the child executes the selected task independently. The parent remains available to accept more tasks.

## Repository files

| File | Purpose |
|---|---|
| `src/interactive_demo/child_process_tasks.c` | The main C program. It displays the task menu, reads the user input, creates a child process for each task, executes the selected task, and waits for the children before exiting. |
| `data/word_count_sample.txt` | A small input file used to test the Word Count task. Enter this path when selecting option 3. |
| `docs/expected_output.txt` | An example of the terminal output after running a Sum task. PID values and message order may change between runs. |
| `docs/interactive_demo.md` | Explains the task requirements, the purpose of every file, and how to compile and run the program. |

## Available tasks

1. Calculate the sum from 1 to `N`.
2. Calculate the factorial of `N`.
3. Count the words in a text file.

Each selected task runs inside its own child process.

## Compile on Linux

Run these commands from the repository root.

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

## Current scope

This submission covers **creating child processes to execute independent tasks**. Full task-status monitoring, task queues, worker assignment, statistics, and completion reports will be added in the following project parts.
