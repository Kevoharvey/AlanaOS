# Phase 1 Integrated Application — Processes and System Calls

## 1. Phase 1 overview

Phase 1 demonstrates the process lifecycle in one application: the parent creates child processes with `fork()`, replaces selected child program images with worker modes using `execvp()`, collects them with `waitpid()`, and records the result for each task. The original four standalone task programs remain separate and unchanged.

## 2. Integrated architecture

The integrated application is a single executable. It runs as a manager by default and as a worker when started with `--worker` arguments.

```text
Manager process
  ├─ fork → execvp same executable, worker mode long → success (status 0)
  ├─ fork → execvp same executable, worker mode fail → nonzero exit (status 7)
  ├─ fork → execvp same executable, worker mode signal → SIGTERM
  └─ fork → execvp unavailable command → exec failure (status 127)
         ↓
  waitpid(WNOHANG) check, then blocking waitpid() collection
         ↓
  ProcessInfo records, final table, and summary
```

Three children are actual worker modes of the same executable. The fourth child deliberately tries to execute a nonexistent command so that the integration also demonstrates `execvp()` failure handling. It is still a real forked process and is collected by the parent.

## 3. Parent-child workflow

1. The manager initializes four `ProcessInfo` records in `PENDING` state and prints the initial table.
2. It calls `fork()` once for each task. The parent records the returned PID and marks the record `RUNNING`.
3. In each successful worker child, the program prints its PID and PPID before calling `execvp()`.
4. For worker tasks, the child executes the same binary with `--worker`, a mode, task ID, and expected PID as arguments. The mode checks that `getpid()` still matches the PID passed before exec.
5. Task 4 calls `execvp()` with a deliberately unavailable command. If exec fails, the child uses `perror()` and exits with status 127.
6. The manager checks the long worker with `waitpid(..., WNOHANG)`, then uses blocking `waitpid()` calls for each child not already collected.
7. The manager decodes statuses, updates each record, prints the final table, and summarizes all processes.

The long worker performs a timed CPU calculation using `clock_gettime()` so the manager can observe a live child with `WNOHANG`. The manager does not use `sleep()` in place of `waitpid()`.

## 4. `fork()`

`fork()` creates a child process. A negative result means creation failed, zero is returned in the child, and the parent receives the child's positive PID. The manager handles a fork failure with `perror()`, marks the task as failed/not created, and continues attempting other tasks.

## 5. `execvp()` and PID preservation

`execvp(file, args)` searches `PATH` when `file` has no slash, then replaces the calling process image with the selected program. It does not create a new process, so the PID does not change. The manager uses `argv[0]` as the worker executable path; for the documented command from the repository root, that path is `./Phase_1/phase1_integrated` and remains valid in the forked child.

Before exec, the child passes its PID as an argument. After exec, the worker compares that expected PID with `getpid()` and reports `PID preserved: YES`. A failed `execvp()` returns to the child, which reports the system error and exits 127.

## 6. `waitpid()` and zombie prevention

- `waitpid(pid, &status, WNOHANG)` checks the long worker without blocking. A zero return means that child is still running.
- `waitpid(pid, &status, 0)` blocks for a selected child and collects its termination status.
- Both wait paths retry when interrupted with `EINTR`.
- The parent collects every successfully created child, including the child whose `execvp()` failed. This prevents unreaped children from remaining as zombies after the manager finishes.

If the long worker has already finished when the non-blocking check occurs, the manager still records its status and does not wait for it a second time. The final scenario check reports that the expected live-child demonstration was not observed.

## 7. PID, PPID, and exit status

`getpid()` returns the current process ID; `getppid()` returns its parent process ID. Each worker prints both before/after exec where applicable. The manager stores the child PID from `fork()` and its own PID as the child's parent PID.

The manager calls `WIFEXITED()` before reading `WEXITSTATUS()`. Status 0 becomes `COMPLETED`; any nonzero normal exit becomes `FAILED`. It calls `WIFSIGNALED()` before reading `WTERMSIG()`; signal termination becomes `TERMINATED` and the signal number is stored separately. The integrated scenarios expect status 7 from the failure worker, status 127 from the failed exec, and `SIGTERM` from the signal worker.

## 8. Process tracking structure

`ProcessInfo` contains the required fields:

- `task_id`
- `pid`
- `parent_pid`
- `execution_status`
- `exit_code`
- `termination_signal`
- `collection_status`

The structure also keeps a task name, worker mode, and exec-failure flag for the manager. Collection states distinguish `NOT STARTED`, `PENDING`, `COLLECTED`, `NOT CREATED`, and `ERROR`. A signal-terminated process has `N/A` for its normal exit code and its signal in the signal column.

The process table displays task ID, PID, PPID, status, exit code, signal, and collection status. Summary totals count the four planned worker records; the manager itself is reported separately and is not included in those child-task statistics.

## 9. Function-by-function explanation

- `execution_status_name()` and `collection_status_name()` convert enum values to table labels.
- `print_process_table()` prints the initialized, launched, or final process records.
- `elapsed_seconds()` calculates the time used by the long worker.
- `run_long_calculation()` does a CPU-bound checksum for a bounded period so the non-blocking check can observe a live worker.
- `run_worker_mode()` parses worker arguments, validates PID preservation, and runs the success, failure, or signal task.
- `launch_worker()` prints the pre-exec identity and calls `execvp()` for either the same executable or the deliberate missing-command case.
- `record_wait_status()` decodes a collected child status and updates its `ProcessInfo` record.
- `check_nonblocking()` performs and reports the `WNOHANG` check.
- `collect_child()` performs a blocking wait for one PID, retries `EINTR`, and records collection errors.
- `expected_outcome_matches()` checks the four demonstration outcomes.
- `print_summary()` counts planned, created, completed, failed, signal-terminated, and collected processes.
- `run_parent()` initializes records, forks workers, monitors them, collects them, and prints the report.
- `main()` dispatches to worker mode after exec or starts the manager mode.

## 10. Compilation instructions

Run from the repository root on Ubuntu/Linux:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/phase1_integrated.c -o Phase_1/phase1_integrated
```

## 11. Execution instructions

Run from the repository root so the documented relative executable path can be reused by children:

```bash
./Phase_1/phase1_integrated
```

## 12. Expected output

PIDs and message order vary. The important results are three workers started through the same executable, one `execvp()` failure with status 127, a successful `WNOHANG` check, one successful exit, one nonzero exit, one signal termination, unchanged worker PIDs across exec, and every child collected.

```text
[MAIN] Phase 1 integrated manager started | PID: 7000
[PARENT] Recorded Task 1 PID 7001 | PPID: 7000
[PARENT] Recorded Task 2 PID 7002 | PPID: 7000
[PARENT] Recorded Task 3 PID 7003 | PPID: 7000
[PARENT] Recorded Task 4 PID 7004 | PPID: 7000
[WORKER] Task 1 mode=long | PID after exec: 7001 | PPID: 7000 | expected PID: 7001 | PID preserved: YES
[WORKER] Task 2 mode=fail | PID after exec: 7002 | PPID: 7000 | expected PID: 7002 | PID preserved: YES
[WORKER] Task 3 mode=signal | PID after exec: 7003 | PPID: 7000 | expected PID: 7003 | PID preserved: YES
[PARENT] WNOHANG: Task 1 PID 7001 is still running; parent did not block.
[CHILD] execvp failed: No such file or directory
[PARENT] Task 1 PID 7001 exited normally with code 0.
[PARENT] Task 2 PID 7002 exited normally with code 7.
[PARENT] Task 3 PID 7003 terminated by signal 15.
[PARENT] Task 4 PID 7004 exited normally with code 127.

=== FINAL SUMMARY ===
Total Processes: 4
Created Processes: 4
Completed Processes: 1
Failed Processes: 2
Signal-Terminated Processes: 1
Collected Processes: 4
WNOHANG Check: PASSED
Expected Scenarios: 4/4
Overall Result: PASSED
```

## 13. Error handling

- `fork()` failures are reported with `perror()` and do not prevent attempts to create later tasks.
- `execvp()` failures are reported with `perror()` and the child exits 127.
- `waitpid()` retries `EINTR`; other errors update the collection state to `ERROR` and make the final result fail.
- Normal exit codes are read only after `WIFEXITED()`. Signal numbers are read only after `WIFSIGNALED()`.
- Unexpected worker exit codes, signals, missing PIDs, or uncollected children cause the integrated run to report failure.

## 14. Test record

**Date:** 2026-12-17. The requested build and run were executed in Ubuntu WSL.

Compilation command:

```bash
gcc -Wall -Wextra -std=c11 Phase_1/phase1_integrated.c -o Phase_1/phase1_integrated
```

**Compilation: PASSED.** The compiler emitted no warnings or errors, and the command exited with status 0.

Execution command:

```bash
./Phase_1/phase1_integrated
```

**Execution: PASSED.** The program exited with status 0.

| Test | Objective | Expected result | Actual result | Status |
|---|---|---|---|---|
| Multiple child creation | Launch several separate child processes. | At least three children are created and tracked. | Four children were created: PIDs 2673, 2674, 2675, and 2676; parent PID was 2654. | PASS |
| Successful `execvp()` | Run a real worker mode from the same executable. | Worker starts and exits successfully. | Task 1 ran the `long` mode and exited with code 0. | PASS |
| PID preservation | Compare PID before exec and in worker mode after exec. | PID stays unchanged. | Tasks 1–3 printed `PID preserved: YES`; e.g. Task 1 PID was 2673 before and after exec. | PASS |
| Failed `execvp()` | Exercise an unavailable command. | Child reports the error and exits 127. | Task 4 printed `No such file or directory`; parent collected exit code 127. | PASS |
| Successful worker termination | Decode a normal zero exit. | Status `COMPLETED`, code 0. | Task 1, PID 2673, completed with code 0. | PASS |
| Nonzero worker exit | Decode a normal nonzero exit. | Status `FAILED`, code 7. | Task 2, PID 2674, exited with code 7. | PASS |
| Signal termination | Detect a child ended by signal. | Status `TERMINATED`, signal 15. | Task 3, PID 2675, was terminated by `SIGTERM` (15). | PASS |
| `WNOHANG` behavior | Check a live child without blocking. | Return indicates child is still running. | Parent reported Task 1 PID 2673 still running and continued without blocking. | PASS |
| Blocking `waitpid()` | Collect children that have not already been collected. | Parent blocks for each selected PID and reads its status. | Blocking waits collected Tasks 1–4 individually. | PASS |
| Process tracking | Record PID, PPID, status, exit code, signal, and collection state. | Final table matches observed child outcomes. | Final table showed completed 0, failed 7, terminated 15, failed 127; each record had PPID 2654 and `COLLECTED`. | PASS |
| Collect all children | Prevent unreaped children at shutdown. | All created children are collected. | Summary reported 4 created and 4 collected. | PASS |

Actual summary output:

```text
Total Processes: 4
Created Processes: 4
Completed Processes: 1
Failed Processes: 2
Signal-Terminated Processes: 1
Collected Processes: 4
WNOHANG Check: PASSED
Expected Scenarios: 4/4
Overall Result: PASSED
```

The fork- and wait-system-call error paths are implemented, but resource-exhaustion failures were not deliberately induced during this run.

## Viva questions and answers

1. **What is a process?**  
   A process is a program that is running.

2. **What does `fork()` do?**  
   It creates a child process from the calling process.

3. **What does `fork()` return to the parent?**  
   It returns the PID of the new child.

4. **What does `fork()` return to the child?**  
   It returns zero.

5. **What does a negative `fork()` result mean?**  
   The child could not be created.

6. **What does `execvp()` do?**  
   It replaces the current process program with another program.

7. **Does `execvp()` create a new process?**  
   No. It changes the program image of the current process.

8. **Does the PID change after a successful exec?**  
   No. The process keeps the same PID.

9. **Why does this program execute itself as a worker?**  
   One binary contains both the manager and worker modes, selected by arguments.

10. **What are `argv` arguments used for in worker mode?**  
    They select the worker action and carry its task ID and expected PID.

11. **What does the `p` mean in `execvp()`?**  
    It searches `PATH` for a command when the file name has no slash.

12. **What happens when `execvp()` fails?**  
    It returns to the child code, which reports the error and exits 127.

13. **What is `waitpid()` used for?**  
    It waits for or checks a selected child and collects its status.

14. **What does `WNOHANG` do?**  
    It makes `waitpid()` return immediately when the child has not finished.

15. **What does a zero `waitpid()` result mean with `WNOHANG`?**  
    The selected child is still running.

16. **What does a blocking `waitpid()` do?**  
    It pauses the parent until the selected child can be collected.

17. **Why retry `waitpid()` after `EINTR`?**  
    A signal interrupted the call, so retrying lets the parent complete collection.

18. **How does the manager detect normal termination?**  
    It checks `WIFEXITED(status)`.

19. **How does the manager read a normal exit code?**  
    It uses `WEXITSTATUS(status)` after `WIFEXITED()` is true.

20. **How does the manager detect signal termination?**  
    It checks `WIFSIGNALED(status)` and reads `WTERMSIG(status)`.

21. **What is a zombie process?**  
    It is an exited child whose parent has not collected its status.

22. **How does this program prevent leftover zombies?**  
    It collects every child it successfully created with `waitpid()`.

23. **What is the difference between PID and PPID?**  
    PID identifies a process; PPID identifies its parent process.

24. **What does `FAILED` mean in the tracking table?**  
    The process exited normally with a nonzero code, or a creation/monitoring error occurred.

25. **Why is exit code 127 used for exec failure?**  
    It is a common code for a command that could not be found or started.

26. **Why does the long worker use a calculation instead of sleeping?**  
    The calculation keeps it busy long enough to demonstrate `WNOHANG` while the parent still uses `waitpid()` for monitoring.
