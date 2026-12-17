# 📘 AlanaOS Phase 1 & Phase 2 Code Documentation

This document walks through every Phase 1 and Phase 2 source file **one block of code at a time**: what each block does, and why it is written that way.

* **Phase 1** covers *processes*: creating them with `fork()`, replacing them with `execvp()`, waiting for them with `waitpid()`, and tracking how each one ended.
* **Phase 2** covers *concurrency*: a circular task queue, pipes between processes, POSIX threads, mutexes, semaphores, condition variables, and finally all of them working together across processes through shared memory.

---

## 📂 File Overview

| Phase | File | What it shows |
| --- | --- | --- |
| 1 | [`task_01_process_creation.c`](../Phase_1/Tasks/task_01_process_creation.c) | `fork()` creates two children that run independent work |
| 1 | [`task_02_process_execution.c`](../Phase_1/Tasks/task_02_process_execution.c) | `execvp()` replaces a child with the `ps` program |
| 1 | [`task_03_process_synchronization.c`](../Phase_1/Tasks/task_03_process_synchronization.c) | Blocking and non-blocking `waitpid()`; exit codes and signals |
| 1 | [`task_04_process_tracking.c`](../Phase_1/Tasks/task_04_process_tracking.c) | A process table that records each child's PID, status, exit code and signal |
| 1 | [`phase1_integrated.c`](../Phase_1/phase1_integrated.c) | All of Phase 1 in one program that re-executes itself as a worker |
| 2 | [`task_01_shared_task_queue.c`](../Phase_2/Tasks/task_01_shared_task_queue.c) | A fixed-size circular FIFO queue of tasks |
| 2 | [`task_02_ipc_communication.c`](../Phase_2/Tasks/task_02_ipc_communication.c) | Parent and workers exchange structs through pipes |
| 2 | [`task_03_worker_threads.c`](../Phase_2/Tasks/task_03_worker_threads.c) | Four POSIX threads each compute a different result |
| 2 | [`task_04_mutex_semaphore.c`](../Phase_2/Tasks/task_04_mutex_semaphore.c) | A mutex protects a counter; a semaphore limits resource users |
| 2 | [`task_05_worker_synchronization.c`](../Phase_2/Tasks/task_05_worker_synchronization.c) | Producer–consumer queue with a condition variable |
| 2 | [`phase2_integrated.c`](../Phase_2/phase2_integrated.c) | Processes + threads + shared memory + pipes + all three sync primitives |

## 🛠️ Building and Running

Every file is a standalone program. From the repository root:

```bash
gcc -std=c11 -Wall -Wextra -pthread Phase_1/phase1_integrated.c -o phase1
```

```bash
gcc -std=c11 -Wall -Wextra -pthread Phase_2/phase2_integrated.c -o phase2
```

Swap in any task file the same way, e.g. `Phase_2/Tasks/task_03_worker_threads.c`. Each program exits with `0` when all of its own checks pass and `1` otherwise. The compiled names above are already listed in `.gitignore`.

> ⚠️ **Linux only for two programs.** `task_04_mutex_semaphore.c` and `phase2_integrated.c` use unnamed semaphores (`sem_init`). macOS does not implement them, so on a Mac they compile with a deprecation warning and then stop with `sem_init: Function not implemented`. Run them on Linux (or in a Linux container/VM). Everything else runs on both.

## 🧠 Key Terms

| Term | Meaning |
| --- | --- |
| **PID / PPID** | Process ID, and the ID of the process that created it |
| **`fork()`** | Copies the calling process. Returns `0` in the child, the child's PID in the parent, `-1` on failure |
| **`execvp()`** | Replaces the current program with another one. The PID stays the same. Returns only on failure |
| **`waitpid()`** | Waits for a child to end and collects its status. With `WNOHANG` it returns `0` immediately if the child is still running |
| **Zombie** | A child that has ended but has not been collected with `wait`/`waitpid` yet |
| **`EINTR`** | "Interrupted by a signal". The call did nothing and should simply be retried |
| **Pipe** | A one-way byte channel: write to `fd[1]`, read from `fd[0]` |
| **Thread** | A second line of execution inside the *same* process, sharing its memory |
| **Mutex** | A lock: only one thread at a time may hold it |
| **Semaphore** | A counter: `sem_wait` takes one unit (blocking at 0), `sem_post` gives one back |
| **Condition variable** | Lets a thread sleep until another thread signals that something changed |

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

# 🧩 Phase 1 — Process Management

## Task 1 — Process Creation

📄 [`Phase_1/Tasks/task_01_process_creation.c`](../Phase_1/Tasks/task_01_process_creation.c)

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

📄 [`Phase_1/Tasks/task_02_process_execution.c`](../Phase_1/Tasks/task_02_process_execution.c)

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

📄 [`Phase_1/Tasks/task_03_process_synchronization.c`](../Phase_1/Tasks/task_03_process_synchronization.c)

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

📄 [`Phase_1/Tasks/task_04_process_tracking.c`](../Phase_1/Tasks/task_04_process_tracking.c)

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

📄 [`Phase_1/phase1_integrated.c`](../Phase_1/phase1_integrated.c)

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

# 🧩 Phase 2 — Concurrency and Synchronization

## Task 1 — Shared Task Queue

📄 [`Phase_2/Tasks/task_01_shared_task_queue.c`](../Phase_2/Tasks/task_01_shared_task_queue.c)

**Goal:** a fixed-size **circular** FIFO queue. This data structure is used again in Tasks 5 and the integrated program.

### Block 1 · Types (lines 4–28)

```c
typedef struct { int task_id; char task_name[64]; int priority; TaskStatus status; } Task;
typedef struct { Task tasks[10]; int front; int rear; int count;
                 unsigned long total_inserted, total_removed; } TaskQueue;
```

`front` is the index of the next task to remove. `rear` is the index of the **last task added**. `count` is how many tasks are stored. `count` is what makes "full" and "empty" easy to tell apart, because `front == rear` alone is ambiguous in a circular buffer.

### Block 2 · `initialize_queue()`, `is_empty()`, `is_full()` (lines 45–63)

`initialize_queue()` zeroes everything and sets `rear = CAPACITY - 1`, so the first `enqueue` wraps it to index `0`. Every function treats a `NULL` queue safely.

### Block 3 · `enqueue()` and `dequeue()` (lines 65–89)

```c
queue->rear  = (queue->rear + 1) % QUEUE_CAPACITY;   /* enqueue: advance then write */
queue->front = (queue->front + 1) % QUEUE_CAPACITY;  /* dequeue: read then advance  */
```

The `% QUEUE_CAPACITY` is the "circular" part: after slot 9 comes slot 0, so slots freed at the front are reused. Both functions return `1` on success and `0` when the queue is full or empty, and they update the lifetime counters.

### Block 4 · `peek()`, `display_queue()`, `update_task_status()`, `get_queue_size()`, `clear_queue()` (lines 91–149)

Walking the queue always uses `(front + offset) % CAPACITY` for `offset` from `0` to `count-1`, which visits the tasks in FIFO order even when they wrap around the end of the array. `update_task_status()` finds a task by ID and changes its status in place. `clear_queue()` resets the queue but keeps the lifetime counters.

### Block 5 · `main()` test script (lines 151–239)

Runs through every queue state:

1. Add tasks 1–10 → the queue is full.
2. Try to add task 11 → rejected, and the program checks that it was.
3. Mark task 2 `RUNNING` and display the queue.
4. Remove 3 tasks (1, 2, 3), then add 11–13. These land in slots 0–2, showing **wraparound**.
5. Remove everything; the tasks come out in order 4…13.
6. Check that removing from an empty queue fails.
7. Print the counters (13 inserted, 13 removed), add two more tasks, and `clear_queue()`.

---

## Task 2 — IPC Communication

📄 [`Phase_2/Tasks/task_02_ipc_communication.c`](../Phase_2/Tasks/task_02_ipc_communication.c)

**Goal:** the parent sends each of two worker processes a task **as a struct through a pipe**, and each worker sends a result struct back through a second pipe.

```text
          requests[0] ─▶  Worker 1  ─▶ responses[0]
 Parent                                              Parent
          requests[1] ─▶  Worker 2  ─▶ responses[1]
```

### Block 1 · Message types (lines 12–30)

`TaskMessage { task_id, type (SUM/FACTORIAL), input }` and `ResultMessage { task_id, worker_pid, result, success }`. They are sent as raw bytes. This works because both ends are the same program on the same machine, so the struct layout is identical.

### Block 2 · `close_fd()` and `close_all_pipes()` (lines 32–56)

`close_fd()` takes a **pointer** to the descriptor and sets it to `-1` before closing. Closing twice is then harmless, so the cleanup code can close "everything" without tracking what was already closed.

### Block 3 · `write_all()` and `read_all()` (lines 58–102)

`write()` and `read()` may move **fewer bytes than requested**. These loops keep going until the whole struct has been transferred, retry on `EINTR`, and treat `0` from `read()` (end of file: the writer closed early) as an error.

### Block 4 · `calculate_task()` (lines 104–129)

Validates the input range: sum up to 1,000,000, factorial up to 20, since 21! does not fit in a `long long`. Then it computes the result. It returns `0` for invalid input.

### Block 5 · `worker_process()` (lines 131–187)

1. **Close every pipe end this worker must not use.** It keeps only its own request read end and its own response write end. This matters: a reader gets end-of-file only once *every* copy of the write end is closed, and after `fork()` each child holds copies of every descriptor.
2. `read_all()` one `TaskMessage`, then close the request pipe.
3. Compute, print, `write_all()` the `ResultMessage`, close the response pipe.
4. Exit `0` only if the calculation succeeded.

### Block 6 · Parent setup (lines 189–228)

All descriptors start at `-1`. `signal(SIGPIPE, SIG_IGN)` means that writing to a pipe whose reader has died returns an `EPIPE` error instead of killing the parent. Then 2 × 2 pipes are created.

### Block 7 · Fork, then close the child-side ends (lines 230–253)

After forking both workers, the parent closes the request read ends and the response write ends. Those belong to the children.

### Block 8 · Send, receive, verify (lines 255–290)

The parent writes task `101` (sum of 1..10) and task `102` (6!), closing each request write end straight after. Then it reads each response and checks the task ID, the worker PID, the success flag, and the value (`55` and `720`).

### Block 9 · Reap and finish (lines 292–325)

Blocking `waitpid()` on each worker, a final `close_all_pipes()`, and an exit code that is `0` only if both workers answered correctly and exited cleanly.

---

## Task 3 — Worker Threads

📄 [`Phase_2/Tasks/task_03_worker_threads.c`](../Phase_2/Tasks/task_03_worker_threads.c)

**Goal:** run four tasks at once as **threads** inside one process.

### Block 1 · `WorkerData` (lines 8–29)

Each thread gets its own struct with its inputs (`task_type`, `input`, `values`, `value_count`) and its outputs (`integer_result`, `decimal_result`, `completed`, `thread_id`). Because every thread writes only to **its own** struct, this task needs no mutex.

### Block 2 · `run_worker()` (lines 31–81)

The thread entry function. It receives a `void *`, which is cast back to `WorkerData *`. It stores `pthread_self()`, runs its task, sets `completed = 1`, prints, and calls `pthread_exit(NULL)`.

| Worker | Task | Expected |
| --- | --- | --- |
| 1 | Sum 1..100 | 5050 |
| 2 | 6! | 720 |
| 3 | Average of {10,…,60} | 35.00 |
| 4 | Maximum of {12, 88, 34, 56, 91, 27} | 91 |

### Block 3 · `result_is_correct()` (lines 83–101)

Checks each worker's result against the table above.

### Block 4 · `main()`: create then join (lines 103–180)

The workers are set up with designated initializers (`.worker_id = 1, ...`). **All four threads are created before any is joined**, so they really do run at the same time. Then each is joined with `pthread_join()`, which works like `waitpid()` for threads. The thread ID stored by the worker is compared with `pthread_equal()`, because `pthread_t` is an opaque type and must not be compared with `==`. Note that `pthread_*` functions **return** an error number instead of setting `errno`, which is why the code uses `strerror(error)`.

---

## Task 4 — Mutex and Semaphore

📄 [`Phase_2/Tasks/task_04_mutex_semaphore.c`](../Phase_2/Tasks/task_04_mutex_semaphore.c) — ⚠️ Linux only (see above)

**Goal:** show the two classic tools side by side:

* a **mutex** makes `++shared_counter` safe when 4 threads do it 1000 times each,
* a **semaphore** initialised to `2` allows at most 2 threads to use a resource at once.

### Block 1 · Shared globals (lines 10–26)

`shared_mutex`, `resource_semaphore`, `shared_counter`, and three variables that measure the semaphore: `active_resource_users`, `peak_resource_users`, `exceeded_resource_limit`.

### Block 2 · `lock_shared_data()` / `unlock_shared_data()` (lines 28–46)

Thin wrappers that report errors from `pthread_mutex_lock`/`unlock`.

### Block 3 · `use_limited_resource()` (lines 48–103)

```text
sem_wait   ──▶ (at most 2 threads past this point)
  lock → ++active, update peak, flag if > 2 → unlock
  compute checksum of shared_resource[] and print
  lock → --active → unlock
sem_post   ──▶ let the next waiting thread in
```

The mutex protects the *bookkeeping*; the semaphore limits the *number of users*. The `goto release_semaphore` labels make sure `sem_post` is **always** called, even after an error. Otherwise one unit would be lost and other threads could block forever.

### Block 4 · `worker_thread()` (lines 105–129)

Locks, increments `shared_counter`, unlocks, 1000 times, then uses the limited resource once. Without the mutex, `++shared_counter` (read, add, write) could interleave between threads and lose updates, so the final count would come out below 4000.

### Block 5 · `main()` (lines 131–205)

`pthread_mutex_init`, `sem_init(&sem, 0, RESOURCE_LIMIT)` (the `0` means shared between threads only), create 4 threads, join them, then verify:

* `shared_counter == 4000`,
* `active_resource_users == 0`,
* the limit of 2 was never exceeded.

Finally it destroys the semaphore and the mutex.

---

## Task 5 — Worker Synchronization (Producer–Consumer)

📄 [`Phase_2/Tasks/task_05_worker_synchronization.c`](../Phase_2/Tasks/task_05_worker_synchronization.c)

**Goal:** the main thread (the **producer**) adds tasks to a shared queue, and 4 worker threads (the **consumers**) sleep until there is work, using a **condition variable**.

### Block 1 · Types and globals (lines 8–32)

A simpler circular queue than Task 1. Here `rear` points to the **next free slot**, so `enqueue` writes first and then advances. The shared state is `task_queue`, `queue_mutex`, `queue_condition`, the `shutdown_workers` flag and `completed_tasks`, all protected by `queue_mutex`.

### Block 2 · `enqueue()` / `dequeue()` (lines 39–61)

The standard circular buffer with no locking inside. Callers must already hold `queue_mutex`.

### Block 3 · `worker_thread()`: the consumer loop (lines 63–131)

```c
lock(queue_mutex);
while (queue empty && !shutdown)
    pthread_cond_wait(&queue_condition, &queue_mutex);
if (queue empty && shutdown) { unlock; return; }
dequeue(task);
unlock(queue_mutex);
result = data * data;           /* work happens OUTSIDE the lock */
lock; ++completed_tasks; unlock;
```

Key points:

* `pthread_cond_wait` **releases the mutex while sleeping** and takes it back before returning, so the producer can get in.
* It is used in a `while`, not an `if`, because wakeups can be spurious, or another worker may have taken the task first.
* A worker exits only when the queue is empty **and** shutdown was requested, so no queued task is ever lost.
* The calculation runs without the lock held, so the workers can actually run in parallel.

### Block 4 · `main()`: setup (lines 133–174)

Initializes the mutex and condition variable, empties the queue, and creates the 4 workers. With nothing queued yet, they immediately go to sleep in `pthread_cond_wait`.

### Block 5 · Producer loop (lines 176–204)

For tasks 1..10: lock, `enqueue({id, id})`, `pthread_cond_signal()` (wakes **one** sleeping worker), unlock.

### Block 6 · Shutdown broadcast (lines 206–223)

Sets `shutdown_workers = 1` and calls `pthread_cond_broadcast()`, which wakes **all** workers. Each one drains whatever is left and then exits.

### Block 7 · Join and verify (lines 225–276)

Joins all threads, then checks under the lock that `completed_tasks == 10` and the queue is empty. Finally it destroys the condition variable and the mutex.

---

## Phase 2 Integrated — `phase2_integrated.c`

📄 [`Phase_2/phase2_integrated.c`](../Phase_2/phase2_integrated.c) — ⚠️ Linux only (see above)

**Goal:** everything from Phase 2 working together **across processes**.

```text
                         ┌──────────── shared memory (mmap) ────────────┐
                         │ mutex · condvar · semaphore · TaskQueue      │
                         │ task_status[10] · counters · shutdown flag    │
                         └──────────────────────────────────────────────┘
       Parent (producer)          ▲                     ▲
         enqueue 10 tasks ────────┘                     │
                                                        │
       Worker process 1 ── thread 1, thread 2 ──────────┤──▶ pipe[0] ──▶ Parent
       Worker process 2 ── thread 3, thread 4 ──────────┘──▶ pipe[1] ──▶ Parent
```

2 processes × 2 threads = **4 consumers** share one queue. Each process reports its results to the parent over its own pipe.

### Block 1 · Types (lines 17–77)

| Type | Lives in | Purpose |
| --- | --- | --- |
| `Task` | the queue | `task_id`, `data`, `priority`, `status`, `task_name` |
| `TaskQueue` | shared memory | circular buffer of 10 |
| `SharedState` | **shared memory** | the process-shared `mutex`, `queue_condition` and `available_slots` semaphore, plus the queue, per-task status, `completed_count`, thread counters and `shutdown` flag |
| `ResultMessage` | the pipe | `task_id`, `worker_pid`, `thread_id`, `result`, `completion_status` |
| `ProcessContext` | each child's own memory | pointer to the shared state, its pipe write end, and a local `result_mutex` |
| `ThreadContext` | each thread | its process context, its thread number, and a `failed` flag |

### Block 2 · Small helpers (lines 79–162)

`report_pthread_error`, `close_fd` (as in Task 2), `lock_shared`/`unlock_shared`, `wait_for_slot`/`post_slot` (`sem_wait` with `EINTR` retry, and `sem_post`), and the Task 5–style `enqueue`/`dequeue`.

### Block 3 · `write_full()` and `read_result()` (lines 164–210)

As in Task 2, but `read_result()` tells three cases apart: **1** for a full message, **0** for a clean end of file (the child closed its pipe, so no more results), **-1** for an error or a partial message. This lets the parent read "until the pipe closes" without knowing in advance how many results each process will send.

### Block 4 · `initialize_shared_state()` (lines 212–271)

This is what makes the synchronization primitives work **between processes**:

```c
pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
pthread_condattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
sem_init(&shared->available_slots, /*pshared=*/1, QUEUE_CAPACITY);
```

By default a mutex only works between threads of one process. The `PSHARED` attribute, combined with placing the object in shared memory, lets threads in *different* processes lock the same mutex. If a later step fails, everything already initialized is torn down again. All task statuses start as `PENDING`.

### Block 5 · `destroy_shared_state()` and `close_unused_child_pipes()` (lines 273–307)

Cleanup for the three primitives. In each child, `close_unused_child_pipes()` closes every read end and every other process's write end, leaving only its own write end open. This is the same end-of-file reasoning as Task 2.

### Block 6 · `calculate_task()` (lines 309–322)

Computes `data²` by adding `data` to itself `data` times. The task data is about 1,000,000, so this is about a million additions per task: deliberately slow, so the threads overlap visibly. The result (~10¹²) fits in a `long long`.

### Block 7 · `send_result()` (lines 324–340)

Two threads in the same process share one pipe write end. `result_mutex` makes sure their messages never interleave byte by byte. (Writes of up to `PIPE_BUF` bytes are atomic anyway, so this is mainly defensive.)

### Block 8 · `worker_thread()`: the consumer (lines 342–452)

1. Under the shared lock, take a global thread number `++next_thread_id` (1–4 across both processes).
2. Loop:
   * lock → `pthread_cond_wait` while the queue is empty and not shut down → exit if empty and shut down;
   * `dequeue`; if that task's shared status is still `PENDING`, mark it `RUNNING` (this stops a task being processed twice) → unlock;
   * **`post_slot()`**: the queue now has one more free slot, which lets the producer add another task;
   * compute without the lock;
   * lock → mark `COMPLETED` and `++completed_count` (or `FAILED`) → unlock;
   * build a `ResultMessage` and `send_result()` it to the parent.

### Block 9 · `worker_process()` (lines 454–532)

The body of each child process. It closes unused pipes, sets up its `ProcessContext` and `result_mutex`, creates 2 threads (incrementing `shared->threads_created` for each), joins them (incrementing `threads_joined`), then closes its pipe. Closing the pipe is the parent's end-of-file signal. It exits `0` only if nothing failed.

### Block 10 · `main()`: shared memory setup (lines 548–595)

```c
shm_open("/alanaos_p2_<pid>", O_CREAT | O_EXCL | O_RDWR, 0600);
ftruncate(fd, sizeof(SharedState));
shared = mmap(NULL, sizeof *shared, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
close(fd);
```

* The name includes the parent's PID, so two runs never collide; `O_EXCL` fails if the name already exists.
* `ftruncate` sets the size of the shared memory object.
* `MAP_SHARED` means that after `fork()` the children see **the same physical memory**, not a copy.
* The descriptor can be closed right after `mmap`; the mapping stays valid.

### Block 11 · Pipes and forking (lines 597–640)

Create one pipe per worker process, fork 2 children (each calls `worker_process()`), then the parent closes all the write ends.

### Block 12 · Producer loop (lines 642–683)

For tasks 1..10:

1. **`wait_for_slot()`**: blocks if the queue is full. The semaphore counts free slots, which is the classic bounded-buffer design.
2. Lock, build the task (`data = 1,000,000 + id`, a priority, a name), remember `expected_data`, `enqueue`, `pthread_cond_signal`, unlock.

### Block 13 · Shutdown (lines 685–697)

Set `shared->shutdown = 1` and broadcast, so every waiting thread wakes, drains the queue and exits.

### Block 14 · Collect results from the pipes (lines 699–734)

For each process, `read_result()` repeats until end of file. Every message is validated: the task ID is in range, the PID matches that process, the thread ID is 1–4, the status is success, and `result == data²`. `seen_tasks[]` counts how many times each task was reported.

### Block 15 · Reap and verify (lines 736–786)

`waitpid()` both children, then under the shared lock confirm:

* 10 completed, the queue is empty, and every `task_status` is `COMPLETED`;
* 4 threads were created, 4 were joined, and 4 IDs were handed out;
* every task was reported **exactly once** through the pipes.

### Block 16 · Summary and teardown (lines 788–816)

The program prints the final summary, then cleans up in reverse order of setup:

1. Close the pipes.
2. `destroy_shared_state`.
3. `munmap`.
4. `shm_unlink`, which removes the name from the system so nothing is left behind.

It ends by printing `Overall status: SUCCESS.` or `FAILED.`, which also sets the exit code.

---

## 🔗 How Phase 1 and Phase 2 Build on Each Other

| Concept | Introduced in | Reused in |
| --- | --- | --- |
| `fork()` three-way branch | P1 Task 1 | every multi-process program |
| `execvp()` + `_exit(127)` | P1 Task 2 | P1 Integrated |
| `waitpid` + `WNOHANG` + `EINTR` retry | P1 Task 3 | P1 Integrated, P2 Task 2, P2 Integrated |
| Status table / lifecycle enum | P1 Task 4 | P1 Integrated, P2 Task 1, P2 Integrated |
| Circular queue | P2 Task 1 | P2 Task 5, P2 Integrated |
| Full-message pipe I/O, closing unused ends | P2 Task 2 | P2 Integrated |
| Create-all-then-join threads | P2 Task 3 | P2 Tasks 4–5, P2 Integrated |
| Mutex + semaphore | P2 Task 4 | P2 Integrated (process-shared) |
| Condition-variable consumer loop | P2 Task 5 | P2 Integrated (process-shared) |
