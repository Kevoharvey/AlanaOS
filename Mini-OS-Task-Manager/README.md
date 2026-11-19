# Mini OS Task Manager

## Phase 1 - Child Processes and Independent Tasks

This phase demonstrates how the Mini OS creates a separate child process for every submitted task. The user selects a task from a menu, the parent process creates a child using `fork()`, and the child executes the selected task independently. The parent remains available to accept more tasks.

## Repository files

| File | Purpose |
|---|---|
| `phase1_child_process_tasks.c` | The main Phase 1 C program. It displays the task menu, reads the user input, creates a child process for each task, executes the selected task, and waits for the children before exiting. |
| `word_count_sample.txt` | A small input file used to test the Word Count task. Enter this filename when selecting option 3. |
| `phase1_expected_output.txt` | An example of the terminal output after running a Sum task. PID values and message order may change between runs. |
| `README.md` | Explains the Phase 1 requirement, the purpose of every file, and how to compile and run the program. |

## Available tasks

1. Calculate the sum from 1 to `N`.
2. Calculate the factorial of `N`.
3. Count the words in a text file.

Each selected task runs inside its own child process.

## Compile on Linux

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic phase1_child_process_tasks.c -o phase1_tasks
```

## Run

```bash
./phase1_tasks
```

For the Word Count task, use:

```text
word_count_sample.txt
```

## Current scope

This submission covers the first Phase 1 requirement: **creating child processes to execute independent tasks**. Full task-status monitoring, task queues, worker assignment, statistics, and completion reports will be added in the following project parts.
