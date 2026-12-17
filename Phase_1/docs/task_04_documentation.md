# Phase 1 — Task 04: Process Tracking

## 1. Task objective

This program maintains an array of process records and displays a monitoring table. Each record contains a task ID, child PID, parent PID, execution status, exit code, termination signal, and whether the parent collected the child.

## 2. Problem being solved

When a parent launches several tasks, it needs to associate each process with its task and remember how that process ended. A tracking record lets the parent display current and final states in one place rather than relying on interleaved child messages.

## 3. Process identifiers

- **PID:** the unique process ID returned by `getpid()` for the current process. In the parent branch of `fork()`, the positive `fork()` return value is the child's PID.
- **PPID:** the parent process ID returned by `getppid()` in the child. The parent records its own `getpid()` value as each child's PPID.

The child prints its own PID and PPID when it starts. The parent stores the corresponding PID and parent PID in the process record.

## 4. Process record and statuses

The `ProcessInfo` structure stores:

- `task_id` and a task name.
- `pid` and `parent_pid`.
- `execution_status`.
- `exit_code` when the child exited normally.
- `termination_signal` when a signal ended the child.
- `collected`, which is set after the parent successfully reaps the child.

The program uses these statuses:

| Status | Meaning |
|---|---|
| `PENDING` | The task record exists, but no child has been created yet. |
| `RUNNING` | The parent created a child and has not collected its final status yet. |
| `COMPLETED` | The child exited normally with status 0. |
| `FAILED` | The child exited with a nonzero status, or process creation/monitoring failed. |
| `TERMINATED` | The child was ended by a signal. |

For a signal-terminated child, the exit-code column displays `N/A`, and the signal column stores the signal number. This avoids confusing a signal with a normal exit code.

## 5. Code execution workflow

1. The parent obtains its PID with `getpid()`, initializes three records as `PENDING`, and prints the initial table.
2. It calls `fork()` for each record. A successful parent branch stores the returned child PID and changes that record to `RUNNING`.
3. Each child prints its PID using `getpid()` and its PPID using `getppid()`, then performs a separate demonstration task.
4. The parent waits for each child by its recorded PID using `waitpid()`, retrying if the call is interrupted by `EINTR`.
5. `WIFEXITED()` and `WEXITSTATUS()` distinguish successful and failed normal exits. `WIFSIGNALED()` and `WTERMSIG()` record signal termination.
6. After successful collection, the parent sets `collected` and prints the final process-tracking table.

The demonstration children produce three final states: a sum task completes with code 0, a task exits with code 5, and a task terminates itself with `SIGTERM`.

## 6. Compilation command

Run from the repository root on Linux:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/Tasks/task_04_process_tracking.c -o task_04
```

## 7. Execution command

```bash
./task_04
```

## 8. Expected output

PIDs and child message order differ between runs. The initial table shows `PENDING`, the next table shows created children as `RUNNING`, and the final table records their outcomes.

```text
[MAIN] Process tracker started | Parent PID: 6000

=== INITIAL TASKS ===
TASK ID  PID      PPID     STATUS       EXIT CODE  SIGNAL   TASK
1        -        6000     PENDING      N/A        -        sum calculation
2        -        6000     PENDING      N/A        -        nonzero exit demonstration
3        -        6000     PENDING      N/A        -        signal termination demonstration

=== FINAL PROCESS TRACKING TABLE ===
TASK ID  PID      PPID     STATUS       EXIT CODE  SIGNAL   TASK
1        6001     6000     COMPLETED    0          -        sum calculation
2        6002     6000     FAILED       5          -        nonzero exit demonstration
3        6003     6000     TERMINATED   N/A        15       signal termination demonstration

[REPORT] Process records with expected outcomes: 3/3
[REPORT] Created children collected: 3/3
[REPORT] Overall result: PASSED
```

## 9. Error handling

- If `fork()` fails, the parent reports the error with `perror()`, marks that record `FAILED`, and continues with other tasks.
- If `waitpid()` is interrupted by `EINTR`, the parent retries it. Other wait errors are reported with `perror()` and counted as monitoring failures.
- The program only reads an exit code after `WIFEXITED()` is true, and only reads a signal number after `WIFSIGNALED()` is true.
- The final result is unsuccessful if a child could not be created or collected, or if the recorded outcomes differ from the demonstration's expected results.

## 10. Test record

**Date:** 2026-12-17. The program was compiled and run in Ubuntu WSL.

Compilation command:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/Tasks/task_04_process_tracking.c -o task_04
```

**Compilation: PASSED.** The command exited with status 0 and produced no compiler warnings or errors.

All runtime checks below were performed with `./task_04`, which exited with status 0.

| Test | Objective | Expected result | Actual result | Status |
|---|---|---|---|---|
| Initial and running records | Show status transitions as tasks are launched. | Records start as `PENDING`; successfully forked children become `RUNNING`. | Initial table showed all three pending; creation table showed all three running. | PASS |
| PID and PPID tracking | Associate each child with its task and parent. | Child PIDs are unique and each PPID matches the parent PID. | Parent PID 2581; child PIDs 2600, 2601, and 2602 each reported PPID 2581 and appeared in their task rows. | PASS |
| Successful completion | Track normal exit status 0. | Task 1 becomes `COMPLETED`, exit code 0. | Task 1 PID 2600 was `COMPLETED`, exit code 0; sum result was 55. | PASS |
| Failed task | Track a nonzero normal exit. | Task 2 becomes `FAILED`, exit code 5. | Task 2 PID 2601 was `FAILED`, exit code 5. | PASS |
| Signal termination | Track signal and distinguish it from an exit code. | Task 3 becomes `TERMINATED`, signal 15, exit code N/A. | Task 3 PID 2602 was `TERMINATED`, signal 15, exit code N/A. | PASS |
| Child collection | Reap every created child. | All three created children are collected. | Final report showed 3/3 created children collected and overall result PASSED. | PASS |

Actual final report:

```text
[REPORT] Process records with expected outcomes: 3/3
[REPORT] Created children collected: 3/3
[REPORT] Overall result: PASSED
```

## Viva questions and answers

1. **What is process tracking?**  
   It is recording information about processes so the parent can identify and monitor each task.

2. **What does PID mean?**  
   PID means process ID, the identifier of a running process.

3. **What does PPID mean?**  
   PPID means parent process ID.

4. **Which function returns the current process ID?**  
   `getpid()`.

5. **Which function returns the parent process ID?**  
   `getppid()`.

6. **How does the parent get a child's PID from `fork()`?**  
   The parent receives the child's PID as the positive return value.

7. **Why is there a task ID as well as a PID?**  
   The task ID identifies the submitted task; the PID identifies the operating-system process running it.

8. **What does `RUNNING` mean in this tracker?**  
   A child was created, and the parent has not yet recorded its final status.

9. **How is a successful process identified?**  
   `WIFEXITED(status)` is true and `WEXITSTATUS(status)` is zero.

10. **How is a failed process identified?**  
    It exits normally with a nonzero exit code, which the tracker stores with status `FAILED`.

11. **How is signal termination tracked?**  
    The tracker uses `WIFSIGNALED()` and stores the signal returned by `WTERMSIG()`.

12. **Why does the signal-terminated record have no exit code?**  
    The process did not exit normally, so the table shows `N/A` for exit code and stores the signal separately.

13. **Why does the parent collect each child with `waitpid()`?**  
    It obtains the child's final status and prevents an unreaped child from remaining as a zombie.
