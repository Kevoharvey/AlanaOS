# 📘 AlanaOS Phase 2 Code Documentation — Concurrency and Synchronization

This document walks through every Phase 2 source file **one block of code at a time**: what each block does, and why it is written that way.

Phase 2 is about *concurrency*: a circular task queue, pipes between processes, POSIX threads, mutexes, semaphores, condition variables, and finally all of them working together across processes through shared memory. It builds on the process basics from Phase 1, which are documented in [`Phase_1/docs/phase1_code_documentation.md`](../../Phase_1/docs/phase1_code_documentation.md).

---

## 📂 File Overview

| File | What it shows |
| --- | --- |
| [`task_01_shared_task_queue.c`](../Tasks/task_01_shared_task_queue.c) | A fixed-size circular FIFO queue of tasks |
| [`task_02_ipc_communication.c`](../Tasks/task_02_ipc_communication.c) | Parent and workers exchange structs through pipes |
| [`task_03_worker_threads.c`](../Tasks/task_03_worker_threads.c) | Four POSIX threads each compute a different result |
| [`task_04_mutex_semaphore.c`](../Tasks/task_04_mutex_semaphore.c) | A mutex protects a counter; a semaphore limits resource users |
| [`task_05_worker_synchronization.c`](../Tasks/task_05_worker_synchronization.c) | Producer–consumer queue with a condition variable |
| [`phase2_integrated.c`](../phase2_integrated.c) | Processes + threads + shared memory + pipes + all three sync primitives |

## 🛠️ Building and Running

Every file is a standalone program. From the repository root:

```bash
gcc -std=c11 -Wall -Wextra -pthread Phase_2/phase2_integrated.c -o phase2
```

Swap in any task file the same way, e.g. `Phase_2/Tasks/task_03_worker_threads.c`. `-pthread` is needed for every file that uses threads. Each program exits with `0` when all of its own checks pass and `1` otherwise.

All Phase 2 programs run on both Linux and macOS.

> 💡 **Why named semaphores?** `task_04_mutex_semaphore.c` and `phase2_integrated.c` create their semaphores with `sem_open()` (named) rather than `sem_init()` (unnamed). macOS does not implement unnamed semaphores: `sem_init` fails there with `Function not implemented`. Named semaphores work on both systems.

## 🧠 Key Terms

| Term | Meaning |
| --- | --- |
| **`fork()` / `waitpid()`** | Create a child process / wait for it to end (see Phase 1) |
| **`EINTR`** | "Interrupted by a signal". The call did nothing and should simply be retried |
| **Circular queue** | A fixed array used as a FIFO whose indices wrap from the last slot back to `0` |
| **Pipe** | A one-way byte channel: write to `fd[1]`, read from `fd[0]` |
| **Thread** | A second line of execution inside the *same* process, sharing its memory |
| **Mutex** | A lock: only one thread at a time may hold it |
| **Semaphore** | A counter: `sem_wait` takes one unit (blocking at 0), `sem_post` gives one back |
| **Named semaphore** | A semaphore created with `sem_open("/name", ...)`. It returns a `sem_t *`, and the name can be removed with `sem_unlink` while the semaphore stays usable |
| **Condition variable** | Lets a thread sleep until another thread signals that something changed |
| **Shared memory** | A memory region (`shm_open` + `mmap`) that several processes can see at once |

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

## Task 1 — Shared Task Queue

📄 [`Phase_2/Tasks/task_01_shared_task_queue.c`](../Tasks/task_01_shared_task_queue.c)

**Goal:** a fixed-size **circular** FIFO queue. This data structure is used again in Task 5 and the integrated program.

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

📄 [`Phase_2/Tasks/task_02_ipc_communication.c`](../Tasks/task_02_ipc_communication.c)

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

📄 [`Phase_2/Tasks/task_03_worker_threads.c`](../Tasks/task_03_worker_threads.c)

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

📄 [`Phase_2/Tasks/task_04_mutex_semaphore.c`](../Tasks/task_04_mutex_semaphore.c)

**Goal:** show the two classic tools side by side:

* a **mutex** makes `++shared_counter` safe when 4 threads do it 1000 times each,
* a **semaphore** initialised to `2` allows at most 2 threads to use a resource at once.

### Block 1 · Shared globals (lines 12–28)

`shared_mutex`, `resource_semaphore` (a `sem_t *`, because named semaphores are handed out as pointers), `shared_counter`, and three variables that measure the semaphore: `active_resource_users`, `peak_resource_users`, `exceeded_resource_limit`.

### Block 2 · `lock_shared_data()` / `unlock_shared_data()` (lines 30–48)

Thin wrappers that report errors from `pthread_mutex_lock`/`unlock`.

### Block 3 · `use_limited_resource()` (lines 50–105)

```text
sem_wait   ──▶ (at most 2 threads past this point)
  lock → ++active, update peak, flag if > 2 → unlock
  compute checksum of shared_resource[] and print
  lock → --active → unlock
sem_post   ──▶ let the next waiting thread in
```

The mutex protects the *bookkeeping*; the semaphore limits the *number of users*. The `goto release_semaphore` labels make sure `sem_post` is **always** called, even after an error. Otherwise one unit would be lost and other threads could block forever.

### Block 4 · `worker_thread()` (lines 107–131)

Locks, increments `shared_counter`, unlocks, 1000 times, then uses the limited resource once. Without the mutex, `++shared_counter` (read, add, write) could interleave between threads and lose updates, so the final count would come out below 4000.

### Block 5 · `main()` (lines 133–213)

```c
snprintf(sem_name, sizeof sem_name, "/alana_t4_%ld", (long)getpid());
resource_semaphore = sem_open(sem_name, O_CREAT | O_EXCL, 0600, RESOURCE_LIMIT);
sem_unlink(sem_name);
```

After `pthread_mutex_init`, the semaphore is created with a starting value of `RESOURCE_LIMIT` (2):

* The name includes the PID, so two runs never collide, and `O_EXCL` fails if the name already exists.
* `sem_unlink` removes the name straight away. The open semaphore keeps working, and nothing is left in the system after the program ends, even if it crashes.

Then it creates 4 threads, joins them, and verifies:

* `shared_counter == 4000`,
* `active_resource_users == 0`,
* the limit of 2 was never exceeded.

Finally it closes the semaphore with `sem_close` and destroys the mutex.

---

## Task 5 — Worker Synchronization (Producer–Consumer)

📄 [`Phase_2/Tasks/task_05_worker_synchronization.c`](../Tasks/task_05_worker_synchronization.c)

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

📄 [`Phase_2/phase2_integrated.c`](../phase2_integrated.c)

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

### Block 1 · Types and the semaphore pointer (lines 17–78)

| Type | Lives in | Purpose |
| --- | --- | --- |
| `Task` | the queue | `task_id`, `data`, `priority`, `status`, `task_name` |
| `TaskQueue` | shared memory | circular buffer of 10 |
| `SharedState` | **shared memory** | the process-shared `mutex` and `queue_condition`, plus the queue, per-task status, `completed_count`, thread counters and `shutdown` flag |
| `ResultMessage` | the pipe | `task_id`, `worker_pid`, `thread_id`, `result`, `completion_status` |
| `ProcessContext` | each child's own memory | pointer to the shared state, its pipe write end, and a local `result_mutex` |
| `ThreadContext` | each thread | its process context, its thread number, and a `failed` flag |

`available_slots_sem` is a global `sem_t *`. It sits outside `SharedState` because a named semaphore lives in the kernel rather than in our memory. It is opened before `fork()`, so both worker processes inherit it.

### Block 2 · Small helpers (lines 80–163)

`report_pthread_error`, `close_fd` (as in Task 2), `lock_shared`/`unlock_shared`, `wait_for_slot`/`post_slot` (`sem_wait` with `EINTR` retry, and `sem_post`), and the Task 5–style `enqueue`/`dequeue`.

### Block 3 · `write_full()` and `read_result()` (lines 165–211)

As in Task 2, but `read_result()` tells three cases apart: **1** for a full message, **0** for a clean end of file (the child closed its pipe, so no more results), **-1** for an error or a partial message. This lets the parent read "until the pipe closes" without knowing in advance how many results each process will send.

### Block 4 · `initialize_shared_state()` (lines 213–278)

This is what makes the synchronization primitives work **between processes**:

```c
pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
pthread_condattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
available_slots_sem = sem_open("/alana_p2_<pid>", O_CREAT | O_EXCL, 0600, QUEUE_CAPACITY);
```

By default a mutex only works between threads of one process. The `PSHARED` attribute, combined with placing the object in shared memory, lets threads in *different* processes lock the same mutex. The semaphore is opened by name and then unlinked right away; because this happens before `fork()`, the worker processes inherit it. If a later step fails, everything already initialized is torn down again. All task statuses start as `PENDING`.

### Block 5 · `destroy_shared_state()` and `close_unused_child_pipes()` (lines 280–314)

Cleanup for the three primitives: `sem_close` for the semaphore, then destroy the condition variable and mutex. In each child, `close_unused_child_pipes()` closes every read end and every other process's write end, leaving only its own write end open. This is the same end-of-file reasoning as Task 2.

### Block 6 · `calculate_task()` (lines 316–329)

Computes `data²` by adding `data` to itself `data` times. The task data is about 1,000,000, so this is about a million additions per task: deliberately slow, so the threads overlap visibly. The result (~10¹²) fits in a `long long`.

### Block 7 · `send_result()` (lines 331–347)

Two threads in the same process share one pipe write end. `result_mutex` makes sure their messages never interleave byte by byte. (Writes of up to `PIPE_BUF` bytes are atomic anyway, so this is mainly defensive.)

### Block 8 · `worker_thread()`: the consumer (lines 349–459)

1. Under the shared lock, take a global thread number `++next_thread_id` (1–4 across both processes).
2. Loop:
   * lock → `pthread_cond_wait` while the queue is empty and not shut down → exit if empty and shut down;
   * `dequeue`; if that task's shared status is still `PENDING`, mark it `RUNNING` (this stops a task being processed twice) → unlock;
   * **`post_slot()`**: the queue now has one more free slot, which lets the producer add another task;
   * compute without the lock;
   * lock → mark `COMPLETED` and `++completed_count` (or `FAILED`) → unlock;
   * build a `ResultMessage` and `send_result()` it to the parent.

### Block 9 · `worker_process()` (lines 461–539)

The body of each child process. It closes unused pipes, sets up its `ProcessContext` and `result_mutex`, creates 2 threads (incrementing `shared->threads_created` for each), joins them (incrementing `threads_joined`), then closes its pipe. Closing the pipe is the parent's end-of-file signal. It exits `0` only if nothing failed.

### Block 10 · `main()`: shared memory setup (lines 555–602)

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

### Block 11 · Pipes and forking (lines 604–647)

Create one pipe per worker process, fork 2 children (each calls `worker_process()`), then the parent closes all the write ends.

### Block 12 · Producer loop (lines 649–690)

For tasks 1..10:

1. **`wait_for_slot()`**: blocks if the queue is full. The semaphore counts free slots, which is the classic bounded-buffer design.
2. Lock, build the task (`data = 1,000,000 + id`, a priority, a name), remember `expected_data`, `enqueue`, `pthread_cond_signal`, unlock.

### Block 13 · Shutdown (lines 692–704)

Set `shared->shutdown = 1` and broadcast, so every waiting thread wakes, drains the queue and exits.

### Block 14 · Collect results from the pipes (lines 706–741)

For each process, `read_result()` repeats until end of file. Every message is validated: the task ID is in range, the PID matches that process, the thread ID is 1–4, the status is success, and `result == data²`. `seen_tasks[]` counts how many times each task was reported.

### Block 15 · Reap and verify (lines 743–793)

`waitpid()` both children, then under the shared lock confirm:

* 10 completed, the queue is empty, and every `task_status` is `COMPLETED`;
* 4 threads were created, 4 were joined, and 4 IDs were handed out;
* every task was reported **exactly once** through the pipes.

### Block 16 · Summary and teardown (lines 795–823)

The program prints the final summary, then cleans up in reverse order of setup:

1. Close the pipes.
2. `destroy_shared_state` (which also `sem_close`s the semaphore).
3. `munmap`.
4. `shm_unlink`, which removes the name from the system so nothing is left behind.

It ends by printing `Overall status: SUCCESS.` or `FAILED.`, which also sets the exit code.


---

## 🔗 How the Phase 2 Tasks Build on Each Other

| Concept | Introduced in | Reused in |
| --- | --- | --- |
| Circular queue | Task 1 | Task 5, Integrated |
| Full-message pipe I/O, closing unused ends | Task 2 | Integrated |
| Create-all-then-join threads | Task 3 | Tasks 4–5, Integrated |
| Mutex + semaphore | Task 4 | Integrated (process-shared) |
| Condition-variable consumer loop | Task 5 | Integrated (process-shared) |
| `fork()`, `waitpid` + `EINTR` retry (from Phase 1) | Phase 1 | Task 2, Integrated |
