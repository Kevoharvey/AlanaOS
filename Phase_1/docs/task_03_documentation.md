# Phase 1 — Task 03: Process Synchronization

## 1. Task objective

This program demonstrates how a parent monitors several child processes with `waitpid()`. It exercises blocking and non-blocking waits, normal success, a nonzero exit status, signal termination, and collecting every created child so no zombie remains after the program finishes.

## 2. Problem being solved

Child processes run independently, so the parent needs a way to learn when each one finishes and why. `waitpid()` lets the parent select a particular child, either wait for it to finish or check without blocking, and collect its termination status.

## 3. Concepts and important functions

- `fork()` creates the child processes used in the demonstration.
- `waitpid(pid, &status, 0)` blocks until the selected child changes to a waitable state, normally until it exits.
- `waitpid(pid, &status, WNOHANG)` returns immediately. It returns `0` when that child has not finished yet.
- `WIFEXITED(status)` checks for normal exit; `WEXITSTATUS(status)` reads its exit code.
- `WIFSIGNALED(status)` checks for signal termination; `WTERMSIG(status)` reads the signal number.
- `EINTR` is handled by retrying an interrupted `waitpid()` call.
- `waitpid()` collects the child's exit information. A terminated child whose status has not been collected is a zombie; this program collects every child it successfully created.

## 4. Blocking and non-blocking behavior

The program creates four children: one exits successfully, one exits with status 7, one sends itself `SIGTERM`, and one runs for five seconds. The parent first calls `waitpid()` with `WNOHANG` for the long-running child. A return of `0` demonstrates that the parent checked without blocking and the child was still running. The parent then uses blocking `waitpid()` calls for each child PID and reports their final statuses.

`wait()` waits for any child. `waitpid()` can wait for one selected PID and accepts options such as `WNOHANG`, so it is useful when the parent tracks multiple specific tasks.

## 5. Code execution workflow

1. The parent creates four children and records each positive `fork()` return value as that child's PID.
2. Each child prints its own PID and parent PID, waits for its configured delay, then exits normally, exits with a nonzero code, or terminates by `SIGTERM`.
3. The parent checks the long-running child with `WNOHANG`. A zero return means it is still running.
4. The parent blocks on each recorded child PID using `waitpid(..., 0)`, retrying if a call is interrupted by `EINTR`.
5. The parent decodes each status using `WIFEXITED`, `WEXITSTATUS`, `WIFSIGNALED`, and `WTERMSIG`.
6. It prints a final report and succeeds only when the expected outcomes occurred and every created child was collected.

## 6. Compilation command

Run from the repository root on Linux:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/Tasks/task_03_process_synchronization.c -o task_03
```

## 7. Execution command

```bash
./task_03
```

## 8. Expected output

PID values and line ordering vary because the operating system schedules processes independently. The important results are a `WNOHANG` return that reports the long-running task is still active, one normal status 0, one normal status 7, one `SIGTERM` termination, and a final report with all four children collected.

```text
[MAIN] Process synchronization demo started | PID: 5000
[PARENT] Creating Task 1 (success).
[PARENT] fork() returned PID 5001 for Task 1.
[PARENT] Creating Task 2 (nonzero exit).
[PARENT] fork() returned PID 5002 for Task 2.
[PARENT] Creating Task 3 (signal termination).
[PARENT] fork() returned PID 5003 for Task 3.
[PARENT] Creating Task 4 (long-running task).
[PARENT] fork() returned PID 5004 for Task 4.
[PARENT] WNOHANG check: Task 4 (PID 5004) is still running; parent did not block.
[PARENT] Blocking waitpid() for Task 1, PID 5001.
[PARENT] Task 1 (success), PID 5001 exited normally with status 0.
[PARENT] Blocking waitpid() for Task 2, PID 5002.
[PARENT] Task 2 (nonzero exit), PID 5002 exited normally with status 7.
[PARENT] Blocking waitpid() for Task 3, PID 5003.
[PARENT] Task 3 (signal termination), PID 5003 was terminated by signal 15.
[PARENT] Blocking waitpid() for Task 4, PID 5004.
[PARENT] Task 4 (long-running task), PID 5004 exited normally with status 0.
[REPORT] Children created: 4/4
[REPORT] Expected exit/signal outcomes: 4/4
[REPORT] Non-blocking running check: PASSED
[REPORT] All created children collected: YES
[REPORT] Overall result: PASSED
```

## 9. Error handling

- A failed `fork()` is reported with `perror()`. The parent continues attempting the other children and later collects every child that did start.
- Blocking and non-blocking `waitpid()` calls retry when interrupted with `EINTR`.
- Other `waitpid()` errors are reported with `perror()` and make the final result fail.
- Child statuses are checked with the appropriate `WIF*` macro before reading an exit code or signal number.
- The program does not claim a successful run if a child was not created, an expected exit/signal outcome was not observed, the long task was not still running during the non-blocking check, or a created child was not collected.

## 10. Test record

**Date:** 2026-12-17. The program was compiled and run in Ubuntu WSL.

Compilation command:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/Tasks/task_03_process_synchronization.c -o task_03
```

**Compilation: PASSED.** The command exited with status 0 and produced no compiler warnings or errors.

All runtime scenarios below were exercised by `./task_03`; the command exited with status 0.

| Test | Objective | Expected result | Actual result | Status |
|---|---|---|---|---|
| Non-blocking check | Confirm the long-running child is not finished when checked with `WNOHANG`. | `waitpid()` returns 0 and the parent does not block. | Task 4, PID 2523, was reported still running. | PASS |
| Normal termination | Decode a successful child exit. | `WIFEXITED` is true and status is 0. | Task 1, PID 2520, exited normally with status 0. | PASS |
| Failed exit status | Decode a nonzero child exit. | `WIFEXITED` is true and status is 7. | Task 2, PID 2521, exited normally with status 7. | PASS |
| Signal termination | Detect a child terminated by a signal. | `WIFSIGNALED` is true and `WTERMSIG` is `SIGTERM` (15). | Task 3, PID 2522, was terminated by signal 15. | PASS |
| Blocking collection and zombie prevention | Collect each created child by PID. | All four created children are collected. | The report showed 4/4 children created, 4/4 expected outcomes, all children collected, and overall result PASSED. | PASS |
| Parent-child identity | Verify each child reports its parent and has a distinct PID. | Four unique child PIDs and each PPID equals the parent PID. | Parent PID 2501; child PIDs 2520, 2521, 2522, and 2523 each reported PPID 2501. | PASS |

The actual final report was:

```text
[REPORT] Children created: 4/4
[REPORT] Expected exit/signal outcomes: 4/4
[REPORT] Non-blocking running check: PASSED
[REPORT] All created children collected: YES
[REPORT] Overall result: PASSED
```

## Viva questions and answers

1. **What is process synchronization?**  
   It is coordination that lets processes report completion and share results safely.

2. **What does `waitpid()` do?**  
   It waits for or checks a selected child and collects its status.

3. **What is the difference between `wait()` and `waitpid()`?**  
   `wait()` waits for any child; `waitpid()` can select a specific child PID.

4. **What is a blocking wait?**  
   The parent pauses until the selected child finishes or changes to a waitable state.

5. **What does `WNOHANG` do?**  
   It makes `waitpid()` return immediately if the child has not finished.

6. **What does `waitpid()` return when a `WNOHANG` child is still running?**  
   It returns zero.

7. **What is a zombie process?**  
   It is a terminated child whose parent has not yet collected its exit status.

8. **How does the program avoid leaving zombies?**  
   It calls `waitpid()` for every child it created and collects the status.

9. **How do you check for normal child termination?**  
   Use `WIFEXITED(status)`.

10. **How do you read the normal exit code?**  
    Use `WEXITSTATUS(status)` after `WIFEXITED(status)` is true.

11. **How do you detect signal termination?**  
    Use `WIFSIGNALED(status)` and then `WTERMSIG(status)` to get the signal number.

12. **Why retry `waitpid()` after `EINTR`?**  
    A signal interrupted the call before it collected the child, so retrying completes the wait.

13. **Why does this program wait for specific PIDs?**  
    It tracks each child separately and can associate each result with its task.
