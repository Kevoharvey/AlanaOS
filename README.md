# Mini OS - Phase 1 Independent Tasks

This program demonstrates how a parent process creates child processes to execute independent tasks. The user selects one of three tasks from a menu: sum calculation, factorial calculation, or word counting. Each task runs inside a separate child process created using `fork()`, while the parent remains available to accept more tasks.

All C code is contained in one file: `mini_os_phase1.c`.

## Compile on Linux

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic mini_os_phase1.c -o mini_os_phase1
```

## Run

```bash
./mini_os_phase1
```

For the word-count task, enter `sample.txt` as the file path.
