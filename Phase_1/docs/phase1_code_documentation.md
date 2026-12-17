# 📘 AlanaOS Phase 1 Code Documentation — Process Management

This document walks through every Phase 1 source file **one block of code at a time**: what each block does, and why it is written that way.

Phase 1 is about *processes*: creating them with `fork()`, replacing them with `execvp()`, waiting for them with `waitpid()`, and tracking how each one ended. Phase 2 is documented separately in [`Phase_2/docs/phase2_code_documentation.md`](../../Phase_2/docs/phase2_code_documentation.md).

---

## 📂 File Overview

| File | What it shows |
| --- | --- |
| [`task_01_process_creation.c`](../Tasks/task_01_process_creation.c) | `fork()` creates two children that run independent work |
| [`task_02_process_execution.c`](../Tasks/task_02_process_execution.c) | `execvp()` replaces a child with the `ps` program |
| [`task_03_process_synchronization.c`](../Tasks/task_03_process_synchronization.c) | Blocking and non-blocking `waitpid()`; exit codes and signals |
| [`task_04_process_tracking.c`](../Tasks/task_04_process_tracking.c) | A process table that records each child's PID, status, exit code and signal |
| [`phase1_integrated.c`](../phase1_integrated.c) | All of Phase 1 in one program that re-executes itself as a worker |

## 🛠️ Building and Running

Every file is a standalone program. From the repository root:

```bash
gcc -std=c11 -Wall -Wextra Phase_1/phase1_integrated.c -o phase1
```

Swap in any task file the same way, e.g. `Phase_1/Tasks/task_03_process_synchronization.c`. Each program exits with `0` when all of its own checks pass and `1` otherwise. All Phase 1 programs run on both Linux and macOS. `task_02_process_execution` also accepts `--missing` to show an `execvp()` failure.

## 🧠 Key Terms

| Term | Meaning |
| --- | --- |
| **PID / PPID** | Process ID, and the ID of the process that created it |
| **`fork()`** | Copies the calling process. Returns `0` in the child, the child's PID in the parent, `-1` on failure |
| **`execvp()`** | Replaces the current program with another one. The PID stays the same. Returns only on failure |
| **`waitpid()`** | Waits for a child to end and collects its status. With `WNOHANG` it returns `0` immediately if the child is still running |
| **Zombie** | A child that has ended but has not been collected with `wait`/`waitpid` yet |
| **Signal** | An asynchronous notification sent to a process; `SIGTERM` asks it to terminate |
| **`EINTR`** | "Interrupted by a signal". The call did nothing and should simply be retried |

## 🔁 Patterns That Repeat Everywhere

Several idioms appear in almost every file. They are explained once here and referred to below.

**1. `#define _POSIX_C_SOURCE 200809L`** at the top of the file asks the C library to expose POSIX functions such as `kill`, `waitpid` and `clock_gettime` while still compiling with `-std=c11`.

**2. Line-buffered output.**

```c
(void)setvbuf(stdout, NULL, _IOLBF, 0);
```

When output goes to a file or pipe, `stdout` is normally *fully* buffered. A `fork()` would then copy unprinted text into the child, and lines would be printed twice. Line buffering flushes after every `\n`. Calling `fflush(NULL)` right before `fork()` gives the same protection.

**3. Retry on `EINTR`.**

```c
do {
    result = waitpid(pid, &status, 0);
} while (result == -1 && errno == EINTR);
```

A signal can interrupt a blocking call before it does anything, so the call is simply repeated. The same idea is used for `sleep()` (which returns the seconds still left), `read`, `write` and `sem_wait`.

**4. `_exit()` in the child, not `exit()`.** `exit()` would run the parent's `atexit` handlers and flush stdio buffers the child inherited. `_exit()` ends the process immediately.

**5. Decoding a wait status.**

```c
if (WIFEXITED(status))        /* ended with exit()/return  */
    code = WEXITSTATUS(status);
else if (WIFSIGNALED(status)) /* killed by a signal         */
    sig = WTERMSIG(status);
```

**6. Self-checking.** Each program compares what happened to what was expected and returns `EXIT_SUCCESS` only if everything matched, so the programs double as tests.


---

## Task 1 — Process Creation

📄 [`Phase_1/Tasks/task_01_process_creation.c`](../Tasks/task_01_process_creation.c)

**Goal:** create two children with `fork()` and show that each one runs on its own, with its own PID, while the parent keeps going.

### Block 1 · Setup (lines 1–7)

Includes `unistd.h` (for `fork`, `getpid`, `getppid`, `sleep`) and `sys/types.h` (for `pid_t`). `CHILD_COUNT` is `2`.

### Block 2 · `run_child()` (lines 9–41)

This is the only code a child ever runs.

1. Prints its own PID and its parent's PID with `getpid()` / `getppid()`.
2. Sleeps for `delay_seconds` (Child 1 → 1 s, Child 2 → 2 s) using the `sleep()` retry loop, so the children visibly finish at different times.
3. Does its independent task: Child 1 sums 1..10 (**55**), Child 2 computes 6! (**720**).
4. Calls `exit(EXIT_SUCCESS)`. This is important: without it the child would return into `main()` and run the parent's loop too, creating extra processes.

### Block 3 · Create the children (lines 43–79)

```c
pid_t fork_result = fork();
if (fork_result < 0)  { perror(...); fork_failed = 1; continue; }
if (fork_result == 0) { run_child(child_number, delay_seconds); }
child_pids[index] = fork_result;   /* only the parent gets here */
```

`fork()` returns three different things, and each branch handles one. In the parent the return value *is* the child's PID, so it is stored in `child_pids[]` and printed. The parent also remembers the longest delay.

### Block 4 · PID report (lines 81–89)

The parent lists each child's PID, or "was not created" if its `fork()` failed.

### Block 5 · Keep the demo open (lines 91–102)

The parent sleeps for `longest_delay + 1` seconds so both children print their results before the parent finishes. This task deliberately does **not** call `wait()`; that is introduced in Task 2. The exit code reports whether any `fork()` failed.

---

## Task 2 — Process Execution

📄 [`Phase_1/Tasks/task_02_process_execution.c`](../Tasks/task_02_process_execution.c)

**Goal:** a child replaces itself with another program using `execvp()`, and the parent waits for it.

### Block 1 · `wait_for_child()` (lines 11–25)

A blocking `waitpid(child_pid, status, 0)` wrapped in the `EINTR` retry loop. Returns `-1` on a real error.

### Block 2 · Argument handling (lines 27–40)

* No arguments → normal run.
* `--missing` → demonstrate what happens when `execvp()` cannot find the program.
* Anything else → print usage and fail.

### Block 3 · Fork and exec in the child (lines 42–81)

The child prints its PID and PPID, then builds an argument vector. `argv`-style arrays always end with `NULL`.

```c
char *const args[] = { "ps", "-o", "pid,ppid,comm", "-p", pid_text, NULL };
execvp(args[0], args);
```

The child passes **its own PID** to `ps`. When `ps` runs, it prints that same PID. This proves that `execvp()` swaps the *program* but keeps the *process*.

In `--missing` mode, the program `alana_command_that_does_not_exist` is used instead.

The code after `execvp()` runs only if the call failed: `perror` explains why, and `_exit(127)` uses the same exit code a shell uses for "command not found".

### Block 4 · Parent waits and reports (lines 83–108)

The parent prints the child's PID, waits for it, and decodes the status: a normal exit prints the exit code, a signal prints the signal number. The program's own exit code follows the child's result, so `--missing` makes the program fail too.

---

## Task 3 — Process Synchronization

📄 [`Phase_1/Tasks/task_03_process_synchronization.c`](../Tasks/task_03_process_synchronization.c)

**Goal:** start four children that end in four different ways, check one without blocking, then collect all of them.

### Block 1 · Data model (lines 11–36)

```c
typedef enum { EXPECT_SUCCESS, EXPECT_FAILURE, EXPECT_SIGNAL, EXPECT_LONG_TASK } ExpectedOutcome;
typedef struct { int task_id; const char *name; unsigned int delay_seconds;
                 ExpectedOutcome expected_outcome; pid_t pid; int collected; int wait_status; } ChildTask;
```

The `tasks[]` table defines each scenario up front:

| Task | Delay | How it ends |
| --- | --- | --- |
| 1 success | 1 s | `_exit(0)` |
| 2 nonzero exit | 2 s | `_exit(7)` |
| 3 signal termination | 3 s | `kill(getpid(), SIGTERM)` |
| 4 long-running task | 5 s | `_exit(0)` |

`pid = -1` means "not created yet"; `collected` and `wait_status` are filled in by the parent later.

### Block 2 · `pause_for()` and `run_child()` (lines 38–83)

`pause_for()` is the `sleep()` retry loop. `run_child()` sleeps for the task's delay, then a `switch` on `expected_outcome` ends the child in the planned way. In the signal case the child sends `SIGTERM` to itself. The `_exit(EXIT_FAILURE)` after `kill()` only runs if the signal somehow did not end the process.

### Block 3 · `report_outcome()` (lines 85–111)

Decodes the wait status and returns `1` only if it matches the plan: status `7` for the failure task, signal `SIGTERM` for the signal task, status `0` for the other two. Anything else counts as a mismatch.

### Block 4 · `collect_child()` (lines 113–132)

Blocking `waitpid()` with `EINTR` retry. Marks the task as `collected`, saves the status, and passes it to `report_outcome()`.

### Block 5 · Create all four children (lines 145–165)

The standard `fork()` three-way branch. `fflush(NULL)` before each `fork()` prevents duplicated output.

### Block 6 · Non-blocking check (lines 167–188)

```c
result = waitpid(long_task->pid, &status, WNOHANG);
```

This targets the 5-second task right after it was created:

* `0` → still running, and the parent did **not** block. This is the expected result, and `nonblocking_check_passed` is set.
* The PID → it had already finished, so its status is stored now.
* `-1` → a real error.

### Block 7 · Collect everyone (lines 190–209)

Loops over the tasks. Any task already collected in Block 6 is reported from its saved status; the rest go through `collect_child()`. Because these waits are blocking and in task order, the parent ends up waiting for each child in turn. Afterwards no zombies remain.

### Block 8 · Final report (lines 211–234)

Confirms that every created child was collected, then prints a `[REPORT]` section: children created, expected outcomes, the `WNOHANG` result, and an overall PASSED/FAILED that becomes the exit code.

---

## Task 4 — Process Tracking

📄 [`Phase_1/Tasks/task_04_process_tracking.c`](../Tasks/task_04_process_tracking.c)

**Goal:** keep a record for each child, a small *process table* like an OS keeps, and print how it changes over the child's lifetime.

### Block 1 · Status enum and `ProcessInfo` (lines 11–32)

```c
typedef enum { STATUS_PENDING, STATUS_RUNNING, STATUS_COMPLETED,
               STATUS_FAILED, STATUS_TERMINATED } ExecutionStatus;
```

`ProcessInfo` holds the task ID, name, `pid`, `parent_pid`, status, `exit_code` (`-1` = not available yet), `termination_signal` and a `collected` flag.

### Block 2 · Helpers (lines 34–57)

`status_name()` turns the enum into text for printing. `pause_for()` is the `sleep()` retry loop.

### Block 3 · `execute_child_task()` (lines 59–92)

* Task 1 sums 1..10 and exits with `0`.
* Task 2 waits 2 s and exits with `5` on purpose.
* Task 3 waits 3 s and sends itself `SIGTERM`.

### Block 4 · `print_process_table()` (lines 94–134)

Prints one row per task in fixed-width columns. Values that don't exist yet are turned into placeholders with `snprintf`: `-` for a missing PID or signal, `N/A` for a missing exit code.

### Block 5 · `expected_outcome_recorded()` (lines 136–151)

Checks that each record ended in the right state: `COMPLETED`/0, `FAILED`/5, or `TERMINATED`/`SIGTERM`.

### Block 6 · Lifecycle in `main()` (lines 153–233)

The table is printed three times, so the state changes can be followed:

1. **INITIAL TASKS**: every record is `PENDING` with no PID.
2. **AFTER PROCESS CREATION**: after each `fork()` the parent stores the PID and sets `RUNNING`. A failed fork marks the task `FAILED`.
3. **FINAL PROCESS TRACKING TABLE**: after a blocking `waitpid()` on each child, the status is decoded. Exit `0` → `COMPLETED`, any other exit → `FAILED` with its code, a signal → `TERMINATED` with its number.

### Block 7 · Report (lines 235–257)

Counts the records that match expectations and the children that were collected, then prints the result and returns it as the exit code.

---

## Phase 1 Integrated — `phase1_integrated.c`

📄 [`Phase_1/phase1_integrated.c`](../phase1_integrated.c)

**Goal:** combine Tasks 1–4 into one manager. Its most interesting trick is that **the program executes itself**: a child calls `execvp()` on the same executable with a `--worker` flag, so one file is both the manager and the worker.

```text
./phase1                        (parent / manager)
  ├─ fork ─▶ child ─ execvp("./phase1 --worker long   1 <pid>")    → exits 0
  ├─ fork ─▶ child ─ execvp("./phase1 --worker fail   2 <pid>")    → exits 7
  ├─ fork ─▶ child ─ execvp("./phase1 --worker signal 3 <pid>")    → SIGTERM
  └─ fork ─▶ child ─ execvp("alanaos_missing_worker_...")          → exits 127
```

### Block 1 · Constants and types (lines 14–49)

* `WORKER_FAILURE_CODE 7`, `EXEC_FAILURE_CODE 127`, `WORK_SECONDS 1.25`.
* `ExecutionStatus` as in Task 4, plus a new `CollectionStatus` (`NOT STARTED`, `PENDING`, `COLLECTED`, `NOT CREATED`, `ERROR`) that tracks whether the parent has reaped the child yet.
* `ProcessInfo` gains `worker_mode` (the mode string passed to the worker) and `force_exec_failure`.

### Block 2 · Name helpers and table printer (lines 51–127)

The same as Task 4, with an extra **COLLECTION** column.

### Block 3 · `elapsed_seconds()` and `run_long_calculation()` (lines 129–163)

This is a real CPU-bound job, unlike `sleep()`. It adds numbers in a loop until 1.25 s have passed on `CLOCK_MONOTONIC` (a clock that never jumps backwards).

* `volatile` on `checksum` stops the compiler from optimizing the loop away.
* `(iterations & 0x3fff) == 0` reads the clock only once every 16,384 iterations, so the loop spends its time working instead of checking the time.

### Block 4 · `run_worker_mode()` (lines 165–235)

This runs **after** `execvp()`, inside the new program image.

1. Checks there are exactly 4 arguments: `--worker <mode> <task-id> <expected-pid>`.
2. Parses the task ID and expected PID with `strtol`. It checks `errno`, that at least one digit was read, and that nothing follows the number, so input like `12abc` is rejected.
3. Compares `getpid()` with the PID the child recorded *before* exec, and prints `PID preserved: YES`. This is direct proof that exec keeps the PID.
4. Runs the requested mode:
   * `long` → `run_long_calculation()`, exit 0.
   * `fail` → sums 1..100 (5050), exit 7.
   * `signal` → computes 10! (3,628,800), then sends itself `SIGTERM`.
5. Exit code `120` means bad arguments; `121` means `kill()` failed.

### Block 5 · `launch_worker()` (lines 237–278)

Runs in the child between `fork()` and `execvp()`.

* For Task 4 (`force_exec_failure`), it execs a program name that does not exist. `execvp()` returns, and the child does `_exit(127)`.
* Otherwise it converts the task ID and its own PID to strings and execs `executable_path` (the parent's `argv[0]`) with the `--worker` arguments.

### Block 6 · `record_wait_status()` (lines 280–304)

The single place where a wait status is written into a `ProcessInfo`: the exit code or signal, the execution status, and `COLLECTED`.

### Block 7 · `check_nonblocking()` and `collect_child()` (lines 306–354)

* `check_nonblocking()` calls `waitpid(..., WNOHANG)` on Task 1 (the 1.25 s CPU job). It returns `1` if the task is still running (the pass case), `0` if it had already finished (the status is recorded), `-1` on error.
* `collect_child()` is the blocking, `EINTR`-safe wait, which then calls `record_wait_status()`.

### Block 8 · `expected_outcome_matches()` and `print_summary()` (lines 356–422)

Defines what "correct" means for each of the 4 scenarios, then counts created, completed, failed, signal-terminated and collected processes for the **FINAL SUMMARY**.

### Block 9 · `run_parent()` (lines 424–530)

The manager's lifecycle:

1. Fill in all 4 records (`PENDING`, `NOT STARTED`); only the last task has `force_exec_failure` set. Print **INITIAL PROCESS RECORDS**.
2. `fork()` each task. The child calls `launch_worker()`, which never returns normally. The parent records the PID and marks the task `RUNNING` / `PENDING` collection. Print **AFTER FORK AND EXEC LAUNCH**.
3. Run the `WNOHANG` check on Task 1.
4. Blocking-collect every child not yet collected.
5. Print the final table and summary, and return success only if every check passed.

### Block 10 · `main()` (lines 532–547)

Decides which role this run of the program plays: `--worker` as the first argument means worker mode, no arguments means manager mode, anything else prints usage.


---

## 🔗 How the Phase 1 Tasks Build on Each Other

| Concept | Introduced in | Reused in |
| --- | --- | --- |
| `fork()` three-way branch | Task 1 | Tasks 2–4, Integrated |
| `execvp()` + `_exit(127)` | Task 2 | Integrated |
| Blocking `waitpid` + `EINTR` retry | Task 2 | Tasks 3–4, Integrated |
| `WNOHANG` non-blocking check | Task 3 | Integrated |
| Status table / lifecycle enum | Task 4 | Integrated |
