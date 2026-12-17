# Phase 1 — Task 01: Process Creation

## 1. Task objective

This program demonstrates how one parent process creates two child processes with the Linux `fork()` system call. Each child reports its process IDs, waits for a different amount of time, and performs its own small calculation.

## 2. What is a process?

A process is a running program. It has its own process ID (PID), memory, and execution state. A process can create child processes to do work independently.

## 3. What is `fork()`?

`fork()` is a system call that creates a new process by duplicating the calling process. After a successful call, both the parent and the child continue from the point where `fork()` returned. The return value tells each process which side of the fork it is running on.

## 4. How `fork()` works

The parent calls `fork()` once for each child. The operating system creates a child process and resumes both processes. The child branch runs the task for that child and exits. The parent branch records the returned PID and continues its loop to create the next child.

The children have different delays: Child 1 waits one second and calculates the sum from 1 to 10; Child 2 waits two seconds and calculates `6!`. Their output order can vary because the operating system schedules processes independently.

## 5. `fork()` return values

- **Negative:** creation failed. The parent reports the error with `perror()`.
- **Zero:** this code is running in the child process.
- **Positive:** this code is running in the parent, and the value is the new child's PID.

## 6. Difference between parent and child

The parent is the process that calls `fork()`. The child is the new process created by that call. Both receive a return from `fork()`, but the parent receives the child's PID while the child receives zero. The child can identify its parent with `getppid()`.

## 7. `getpid()` and `getppid()`

- `getpid()` returns the PID of the process that calls it.
- `getppid()` returns that process's parent PID.

The parent prints its own PID with `getpid()`. Each child prints its PID with `getpid()` and the parent's PID with `getppid()`.

## 8. Code execution workflow

1. The parent prints its PID.
2. It flushes output and calls `fork()` for Child 1.
3. The child prints its PID and parent PID, waits one second, calculates a sum, prints the result, and exits successfully.
4. The parent prints the positive `fork()` return value, which is Child 1's PID.
5. The parent repeats the steps for Child 2, which waits two seconds and calculates a factorial.
6. The parent prints a report containing both child PIDs. A short parent delay keeps the demo output together; it does not collect child exit statuses.

## 9. Compilation command

Run from the repository root on Linux:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/Tasks/task_01_process_creation.c -o task_01
```

## 10. Execution command

```bash
./task_01
```

## 11. Expected output

PIDs and the order of child messages vary between runs. An example is:

```text
[MAIN] Parent Process Started | PID: 4200
[PROCESS] Creating Child 1
[CHILD] Child 1 Started | PID: 4201 | Parent PID: 4200
[CHILD] Child 1 is beginning its independent task.
[PARENT] fork() return value for Child 1: 4201
[PROCESS] Creating Child 2
[CHILD] Child 2 Started | PID: 4202 | Parent PID: 4200
[CHILD] Child 2 is beginning its independent task.
[PARENT] fork() return value for Child 2: 4202
[PARENT] Child PID report (parent PID: 4200)
[PARENT] Child 1 PID: 4201
[PARENT] Child 2 PID: 4202
[PARENT] Keeping the demonstration open for 3 seconds.
[CHILD] Child 1 calculated the sum from 1 to 10: 55
[CHILD] Child 1 Finished | PID: 4201
[CHILD] Child 2 calculated 6!: 720
[CHILD] Child 2 Finished | PID: 4202
[MAIN] Parent Process Finished | PID: 4200
```

## 12. Error handling

If `fork()` returns a negative value, the parent calls `perror()` to show the system error, records that a child failed to start, and continues trying the remaining child. It prints which child was not created and returns `EXIT_FAILURE` if any fork failed. Successfully created children return `EXIT_SUCCESS` after finishing their task. Output is flushed before each fork and after child messages to avoid duplicated buffered text and to make process output visible promptly.

This task intentionally does not use `exec()`, `wait()`/`waitpid()`, IPC, threads, mutexes, or semaphores. Child exit-status collection is handled by a later process-synchronization task.

## Test record

**Date:** 2026-12-17  
**Requested compile command:** `gcc -Wall -Wextra -std=c11 Phase_1/Tasks/task_01_process_creation.c -o task_01`

**Compilation result: FAILED in the available environment.** The default GCC targets Windows (`x86_64-w64-mingw32`), where this Linux/POSIX program's `fork()` and `getppid()` are not declared. The compiler reported:

```text
error: implicit declaration of function 'getppid'
error: implicit declaration of function 'fork'
```

This is a host-toolchain limitation; it does not establish whether the source compiles on Linux. No executable was produced, so the requested `./task_01` command was attempted but could not run:

```text
./task_01: The term './task_01' is not recognized as a name of a cmdlet, function, script file, or executable program.
```

WSL was also checked: the only registered distribution is `docker-desktop`, which has no Bash shell for this build. The Docker Linux engine is not running. Therefore child creation, unique PIDs, parent PID relationships, and runtime output could not be verified here. Re-run the two requested commands on Ubuntu/Linux before marking this task tested.

## Viva questions and answers

1. **What is a process?**  
   A process is a program that is currently running.

2. **What does `fork()` do?**  
   It creates a child process from the process that called it.

3. **How many child processes does this program try to create?**  
   It tries to create two.

4. **What does `fork()` return to the child?**  
   It returns zero.

5. **What does `fork()` return to the parent?**  
   It returns the PID of the new child.

6. **What does a negative `fork()` result mean?**  
   The operating system could not create the child process.

7. **How does the program report a fork error?**  
   The parent calls `perror()`.

8. **What does `getpid()` return?**  
   It returns the PID of the process calling it.

9. **What does `getppid()` return?**  
   It returns the PID of the calling process's parent.

10. **Why do the two children have different delays?**  
    The delays make their independent execution and scheduling easier to observe.

11. **Why does the parent flush output before calling `fork()`?**  
    It prevents buffered text from being printed twice by the parent and child.

12. **Does `fork()` run a child program from a file?**  
    No. It creates a child process. Running a different program requires an `exec()` call, which is outside this task.

13. **Does this program collect child exit statuses?**  
    No. It only demonstrates process creation; waiting and status collection belong to a later task.
