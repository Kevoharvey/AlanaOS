# P2-03: Multiple Worker Threads

## Objective

This program creates four worker threads inside one main process. Each worker performs one independent calculation: sum 1 through 100, calculate 6 factorial, average a predefined array, or find the maximum in another predefined array. A brief equal pause gives the other threads an opportunity to start before the quick calculations finish. The main thread creates all four workers before it begins joining them, then collects and validates each result.

This task uses POSIX threads (`pthread`). It does not use mutexes, semaphores, condition variables, shared memory, pipes, `fork()`, or the P2-01 shared queue.

## Threads and Multithreading

A **thread** is an execution path within a process. **Multithreading** means a process has multiple threads that can make progress during overlapping periods. The main thread creates four workers with `pthread_create()`.

Threads in one process share the process's address space, including its global data and open resources. Each thread has its own execution state and stack. In this program, each worker reads its own argument record and writes only to its own result record. The input arrays are constant. The main thread reads worker results only after `pthread_join()` has completed.

### Process vs. Thread

A process has its own virtual address space and operating-system process identity. Threads belong to a process and share its address space, while each thread has its own execution state and thread ID. Creating threads is useful when related work should run concurrently without creating separate processes.

### Concurrent and Parallel Execution

**Concurrent** work makes progress during overlapping time periods. **Parallel** work runs at the same instant on multiple processor cores. The operating system may schedule these four threads concurrently; whether they run in parallel depends on available processors and scheduling. The program does not rely on a particular completion order.

## POSIX Thread Functions

- `pthread_create()` starts a worker thread with a function and argument pointer. Unlike many system calls, pthread functions return an error number directly; they do not report failure through `errno`.
- `pthread_self()` returns the ID of the calling thread. Each worker records and displays its own ID. The program formats the opaque `pthread_t` bytes for display and uses `pthread_equal()` to compare IDs safely.
- `pthread_join()` waits for one joinable thread to finish and collects its return value. The main thread joins every successfully created worker after the creation loop is complete.
- `pthread_exit()` ends the worker and returns a pointer to its result record. `pthread_join()` receives that pointer, and the main thread verifies that it points to the expected worker result.

## Worker Arguments and Results

`WorkerArgs` contains the worker number, operation, readable task description, optional read-only input array and count, and a pointer to that worker's `WorkerResult`. The `WorkerArgs` and result arrays are allocated in `main()` and remain alive until all created threads are joined. Each worker gets the address of its own stable argument slot; no pointer to a temporary variable is passed to a thread.

`WorkerResult` contains the worker number, the `pthread_self()` ID, completion status, and either an integer or decimal answer. Each worker writes only its own slot. `pthread_join()` synchronizes with the end of that worker, so the main thread validates the result after the worker has stopped writing it.

| Worker | Task | Input | Expected result |
|---|---|---|---:|
| 1 | Sum integers 1 through 100 | Fixed range | 5050 |
| 2 | Factorial | 6 | 720 |
| 3 | Average | `{10, 20, 30, 40, 50, 60}` | 35.00 |
| 4 | Maximum | `{12, 88, 34, 56, 91, 27}` | 91 |

## Shared State, Race Conditions, and Synchronization

A **race condition** can happen when multiple threads access shared mutable data at the same time and at least one access changes it, making the result depend on timing. Synchronization tools such as mutexes are used to coordinate conflicting shared access. This example avoids a shared-state race by giving every worker a distinct result slot and read-only inputs. The main thread accesses those result slots after joining the workers. No mutex is needed for this design.

Thread output order is not fixed. A worker can start or finish before another worker's output appears. Lines include worker numbers and thread IDs so the source of each result stays clear.

## Function-by-Function Explanation

- `format_thread_id()` turns the opaque `pthread_t` representation into printable hexadecimal text. The program still uses `pthread_equal()` for comparisons rather than treating the formatted text as an ID value.
- `status_name()` maps a worker status enum to readable output.
- `brief_execution_delay()` pauses each worker for the same brief duration and retries if interrupted; this makes overlapping thread activity easier to observe without prescribing a completion order.
- `worker_thread()` records its ID using `pthread_self()`, allows other workers a chance to start, performs the assigned operation, stores its result and completion status, prints the result, and finishes with `pthread_exit()`.
- `result_matches_expected()` validates one worker's status, identity, result type, and expected value.
- `report_test()` prints PASS or FAIL and counts the runtime checks.
- `main()` initializes stable arguments and results, displays the main thread ID, calls `pthread_create()` four times before joining, joins each successfully created thread, validates IDs, results, completion state, and returned pointers, and prints the summary.

## Compile and Run

From the repository root in Ubuntu/WSL:

```sh
gcc -Wall -Wextra -std=c11 -pthread Phase_2/Tasks/task_03_worker_threads.c -o task_03_threads
./task_03_threads
```

The program's runtime checks cover successful creation of four workers, distinct IDs, matching `pthread_self()` IDs, independent task completion, all four expected calculations, `pthread_exit()` result values, successful joins, and joining only after worker creation attempts. Run the program repeatedly; worker start, completion, and join output may appear in different orders, while the answers and final checks should remain stable.

## Expected Output

The precise ordering and thread IDs vary between executions. Each worker prints its task, ID, result, and completion status. The main thread prints the expected results and a successful test summary similar to:

```text
[WORKER 1] Thread ID: <thread-id> | Task: sum the integers from 1 through 100 | Result: 5050 | Completion: COMPLETED
[WORKER 2] Thread ID: <thread-id> | Task: calculate factorial of 6 | Result: 720 | Completion: COMPLETED
[WORKER 3] Thread ID: <thread-id> | Task: calculate average of {10, 20, 30, 40, 50, 60} | Result: 35.00 | Completion: COMPLETED
[WORKER 4] Thread ID: <thread-id> | Task: find maximum of {12, 88, 34, 56, 91, 27} | Result: 91 | Completion: COMPLETED
[TEST SUMMARY] Passed: 8/8 | Failed: 0
```

## Test Record

Tested on Ubuntu WSL from the repository root:

- Compile command: `gcc -Wall -Wextra -std=c11 -pthread Phase_2/Tasks/task_03_worker_threads.c -o task_03_threads`
- Compilation: **PASSED**, exit status 0; no warnings or errors were printed.
- Run command: `./task_03_threads`
- Executed three times; each process returned status 0 and reported **8/8 checks passed**, with 0 failures.
- All runs created four distinct worker IDs before the first join. Each worker's `pthread_self()` ID matched the ID returned by `pthread_create()`.
- Every run returned the expected values: Worker 1 = 5050, Worker 2 = 720, Worker 3 = 35.00, Worker 4 = 91. All worker statuses were `COMPLETED`, and `pthread_join()` collected every thread.
- The worker result lines and main-thread join lines appeared in differing relative timing between runs. The program checks results by worker ID and does not require a completion order.

Observed test cases passed in each run: four successful creations; distinct thread IDs; matching `pthread_self()` IDs; independent successful completion; all four correct calculations; each `pthread_exit()` result pointer; successful joins for all workers; and creation attempts completed before joining began.

## Viva Questions and Answers

1. **What is a thread?** — A thread is one path of execution inside a process.
2. **What is multithreading?** — It is the use of multiple threads in one process.
3. **What is a process?** — A process is a running program with its own address space and resources.
4. **How is a thread different from a process?** — Threads in one process share its address space; separate processes have separate address spaces.
5. **What is POSIX pthread?** — It is a standard API for creating and managing threads on POSIX systems.
6. **What does `pthread_create()` do?** — It starts a new thread with a function and an argument.
7. **What does `pthread_join()` do?** — It waits for a thread to finish and collects its return value.
8. **What does `pthread_self()` return?** — It returns the ID of the calling thread.
9. **What does `pthread_exit()` do?** — It ends the calling thread and can provide a return pointer to the joining thread.
10. **What is a thread ID?** — It is a value used by the thread library to identify a thread.
11. **Why does this program use `pthread_equal()`?** — `pthread_t` is opaque, so the API provides `pthread_equal()` for portable comparisons.
12. **What are thread arguments?** — They are data passed to a thread's start routine when it is created.
13. **Why must thread arguments stay valid?** — A worker may read them after the creating function continues, so their storage must still exist.
14. **How does this program keep its arguments valid?** — The argument records are in `main()` and remain alive until all workers are joined.
15. **What is concurrent execution?** — Multiple tasks make progress during overlapping periods.
16. **What is parallel execution?** — Multiple tasks execute at the same instant on separate processing resources.
17. **Are concurrent tasks always parallel?** — No. A system may interleave tasks on one core.
18. **What is shared address space?** — It means threads of one process can access the same process memory.
19. **What is a race condition?** — It is a timing-dependent error caused by conflicting concurrent access to shared mutable data.
20. **Why is synchronization sometimes needed?** — It coordinates access when threads share mutable data.
21. **Why does this example not need a mutex?** — Each worker writes to a separate result record and the main thread reads it only after joining.
22. **What does `pthread_join()` guarantee here?** — When it succeeds, that worker has finished, so the main thread can safely read its result.
23. **What does Worker 1 calculate?** — It sums 1 through 100 and gets 5050.
24. **What does Worker 2 calculate?** — It calculates 6 factorial and gets 720.
25. **What is the average used by Worker 3?** — The average of 10, 20, 30, 40, 50, and 60 is 35.
26. **What maximum does Worker 4 find?** — It finds 91 in its input array.
27. **Does the program depend on a fixed output order?** — No. It identifies each worker and validates each independent result.
28. **How are pthread errors reported?** — The pthread function's returned error number is converted to text with `strerror()`.

