# Phase 1 — Task 02: Process Execution

## 1. Task objective

This program demonstrates how a parent creates a child with `fork()` and then uses `execvp()` in the child to run an external program. The default command is `ps`, which receives options and the child's PID as arguments. A `--missing` option demonstrates what happens when `execvp()` cannot find a command.

## 2. Problem being solved

Creating a process and running a different program are separate operations. `fork()` creates the child process. The `exec` family replaces the child's current program with another program. Combining them lets a parent launch a command while remaining available to monitor the child.

## 3. Concepts and important functions

- `fork()` creates the child. Its positive return in the parent is the child's PID; zero indicates the child branch; a negative return indicates failure.
- `execvp(file, args)` searches directories in `PATH` for `file` and replaces the calling process image with that program. `args` is a null-terminated array of strings; `args[0]` conventionally contains the command name.
- `getpid()` and `getppid()` print the child and parent identities before the replacement.
- `waitpid()` collects this one child after it finishes so the standalone example can report the child's exit status and avoid leaving a zombie. Advanced blocking/nonblocking monitoring scenarios are covered separately in Task 03.
- `perror()` reports fork and exec errors. If `execvp()` fails, the child exits with status 127, a common command-not-found convention.

## 4. Difference between `fork()` and `exec()`

`fork()` creates a new process. `execvp()` does not create another process; it replaces the current process image with the requested program. The process keeps the same PID across a successful exec. In this demo, the child prints its PID before calling `execvp()`, then `ps` prints its own PID and PPID. The PID reported by `ps` should match the value returned by `fork()` to the parent.

## 5. Code workflow

1. The parent prints its PID and calls `fork()`.
2. On a fork failure, the parent reports the error with `perror()` and exits unsuccessfully.
3. In the child, the program prints the child's PID and parent PID.
4. By default, the child calls `execvp("ps", args)` with `-o pid,ppid,comm` and `-p <child-pid>` arguments. `ps` then replaces the child program and reports the same process ID.
5. The parent prints the positive `fork()` return value, which is the child PID, then collects the child using `waitpid()`.
6. The parent reports normal or signal termination. If exec failed, the child prints the error and exits with 127.

## 6. Compilation command

Run from the repository root on Linux:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/Tasks/task_02_process_execution.c -o task_02
```

## 7. Execution commands

Default successful `execvp()` demonstration:

```bash
./task_02
```

Expected `execvp()` failure demonstration:

```bash
./task_02 --missing
```

The second command is expected to print an error and exit unsuccessfully. The child exits with code 127; the parent reports that status and returns `EXIT_FAILURE`.

## 8. Expected output

PID values and message order can differ. The `ps` row should show the same PID that the parent received from `fork()` and the child's original `getpid()` call.

```text
[MAIN] Process execution demo started | Parent PID: 4200
[CHILD] Before execvp() | PID: 4201 | Parent PID: 4200
[CHILD] Calling execvp("ps", args) with arguments: -o pid,ppid,comm -p 4201
[PARENT] fork() return value (child PID): 4201
[PARENT] Waiting for child PID 4201 to finish.
    PID    PPID COMMAND
   4201    4200 ps
[PARENT] Child PID 4201 exited normally with status 0.
```

For `./task_02 --missing`, the child reports that the command could not be found and the parent reports exit status 127.

## 9. Error handling

- If `fork()` fails, `perror()` prints the reason and the parent returns `EXIT_FAILURE`.
- If `execvp()` fails, it returns to the child code. The child calls `perror()` and uses `_exit(127)` so it does not flush copies of the parent's standard I/O buffers.
- The parent retries `waitpid()` if interrupted by `EINTR`. Other wait errors are reported with `perror()`.
- The parent checks `WIFEXITED()`/`WEXITSTATUS()` and `WIFSIGNALED()`/`WTERMSIG()` before interpreting the child status.

## 10. Test record

**Date:** 2026-12-17. Both test cases were compiled and run in Ubuntu WSL.

Compile command:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/Tasks/task_02_process_execution.c -o task_02
```

**Compilation: PASSED** with exit code 0 and no compiler warnings or errors.

**Successful execution: PASSED.** `./task_02` returned exit code 0. Actual process IDs were parent 2469 and child 2470. The child printed PID 2470 before `execvp()`, and the `ps` output showed PID 2470 with PPID 2469 after exec, confirming that the PID was preserved.

```text
[MAIN] Process execution demo started | Parent PID: 2469
[PARENT] fork() return value (child PID): 2470
[PARENT] Waiting for child PID 2470 to finish.
[CHILD] Before execvp() | PID: 2470 | Parent PID: 2469
[CHILD] Calling execvp("ps", args) with arguments: -o pid,ppid,comm -p 2470
    PID    PPID COMMAND
   2470    2469 ps
[PARENT] Child PID 2470 exited normally with status 0.
```

The WSL terminal also printed `your 131072x1 screen size is bogus. expect trouble` before the `ps` table. The command still completed successfully and the reported PID/PPID were correct.

**Exec-failure execution: PASSED.** `./task_02 --missing` returned exit code 1 from the parent program. `execvp()` reported `No such file or directory`; the child exited with the expected status 127, which the parent reported.

```text
[CHILD] Trying a command that is not installed to show exec failure.
[ERROR] execvp failed: No such file or directory
[PARENT] Child PID 2472 exited normally with status 127.
```

## Viva questions and answers

1. **What is `fork()` used for?**  
   It creates a child process from the calling process.

2. **What does `execvp()` do?**  
   It replaces the current process program with another program.

3. **Does `execvp()` create a new process?**  
   No. The calling process continues with a new program image.

4. **Does a successful `execvp()` change the PID?**  
   No. The process keeps its PID.

5. **What does the `p` in `execvp()` mean?**  
   It means the function searches the `PATH` environment variable for the program.

6. **What is the `args` array?**  
   It is a null-terminated list of argument strings passed to the new program.

7. **Why does the child call `execvp()` after `fork()`?**  
   `fork()` creates a separate child, and `execvp()` makes that child run the requested command.

8. **When does `execvp()` return?**  
   It returns only if it fails to start the requested program.

9. **Why does the child exit with status 127 on exec failure?**  
   127 is a common status used to indicate that a command could not be found or started.

10. **Why does the parent call `waitpid()` here?**  
    To collect this child, read its result, and avoid leaving a zombie process.

11. **How does the demo show that the PID survives exec?**  
    It compares the child's PID before exec with the PID printed by the `ps` program that replaced it.

12. **What happens if `fork()` fails?**  
    It returns a negative value, and the parent reports the error with `perror()`.

13. **Why does the program pass `-p` and a PID to `ps`?**  
    They are command-line arguments that tell `ps` to display the selected process, including its PID and parent PID.
