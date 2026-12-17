# AlanaOS Final Integration

## Overview

`Final_Integration/mini_os.c` combines the project’s process-management and multithreading concepts in one C application that runs on Linux and macOS. The implementation uses one main process, two worker processes, three pthread workers in each worker process, a ten-entry shared circular FIFO queue, POSIX shared memory, a process-shared mutex, two named semaphores, and one result pipe per worker process.

The integration combines the concepts from Phase 1 and Phase 2; it does not link or call the standalone task programs.

## Architecture and Phase Connection

The Phase 1 concepts appear in the parent’s use of `fork()`, self-execution with `execvp()`, PID/PPID reporting, worker process status records, and `waitpid()` collection. The Phase 2 concepts appear in the shared task queue, producer-consumer workflow, worker threads, mutex, semaphores, and pipe-based result messages.

The main process creates the shared-memory object and both result pipes before starting workers. Each child closes unused pipe ends and runs the same executable in `--worker` mode through `execvp()`. The worker mode reopens and maps the shared-memory object, creates three threads, and joins every successfully created thread before it exits.

## Main Process Responsibilities

The main process:

1. Resolves its executable path and creates a unique shared-memory name.
2. Creates and maps shared memory with `shm_open()`, `ftruncate()`, and `mmap()`.
3. Initializes the shared queue and process-shared mutex, and creates the two named semaphores with `sem_open()`.
4. Creates one result pipe per worker process, then forks two children.
5. Closes its pipe write ends and submits ten tasks to the queue.
6. Sets the shared shutdown flag and posts worker wakeup permits after submission.
7. Reads results from both pipes, validates them, and reaps the worker processes.
8. Checks task, process, thread, queue, and result totals, then releases shared resources.

## Worker Process Creation and Tracking

The parent calls `fork()` twice. Each child closes both pipe read ends and the other worker’s pipe write end, then calls `execvp()` on the same program with a worker-mode argument. It passes the shared-memory name, worker index, result-pipe descriptor, and expected PID to the new program mode. The worker checks that its PID is unchanged across `execvp()`, maps the shared memory by name, and reopens both semaphores by name with `sem_open()`, because semaphore handles do not survive `execvp()`.

The parent keeps a `ProcessInfo` record for each worker. It records worker ID, PID, parent PID, execution status, exit code, termination signal, and whether the child was collected. `waitpid()` is retried after `EINTR`. The parent distinguishes normal exit (`WIFEXITED()` and `WEXITSTATUS()`) from signal termination (`WIFSIGNALED()` and `WTERMSIG()`). This run expects both workers to exit normally with code zero; error and abnormal-termination paths are reported as failures.

Calling `waitpid()` for each successfully forked child ensures the children are reaped and do not remain as zombies after the parent exits.

## Shared Memory and Task Queue

The parent creates a POSIX shared-memory object named using its PID, sizes it for `SharedState`, and maps it with `MAP_SHARED`. The worker processes open the same object after `execvp()` and map the same shared state.

The queue is a circular FIFO with ten slots and `front`, `rear`, and `count` indexes. Each `Task` stores an ID, input data, status, and task name. The main process is the producer. It submits task IDs 1 through 10 with input values 1,000,001 through 1,000,010. Each task computes the square of its input using repeated addition.

Workers acquire an `available_tasks` semaphore permit before attempting to remove a task. They remove a task while holding the shared mutex, change its shared task status to `RUNNING`, and return an `available_slots` permit after freeing the queue slot. The main process also uses `available_slots` before enqueueing tasks. The circular queue indexes and count are updated only while holding the shared mutex.

## Worker Threads and Synchronization

Each worker process attempts to create three pthread workers, giving six total. Each thread receives a logical thread ID assigned under the shared mutex. The worker waits on `available_tasks`, locks the shared mutex, and removes a task if one is queued. It unlocks the mutex before calculating the square, then locks again to mark the task `COMPLETED` and increment the shared completed count.

The shared mutex is initialized with `PTHREAD_PROCESS_SHARED`. Both semaphores are named POSIX semaphores created with `sem_open()`, using the shared-memory name plus `_t` (`available_tasks`) or `_s` (`available_slots`). Named semaphores are used instead of `sem_init()` because macOS does not implement unnamed semaphores. They live in the kernel rather than in the shared mapping, so each process holds its own `sem_t *` handle to the same semaphore. `available_tasks` wakes consumers for submitted work. `available_slots` counts free queue positions.

Shutdown uses a shared flag and semaphore permits. After all tasks have been submitted, the main process sets `shutdown` and posts six additional task permits, one for each expected thread. A worker exits only after it has obtained a permit and finds the queue empty with shutdown enabled. If tasks are still queued, it removes and processes them first.

## Pipes and Result Collection

Each worker process has one result pipe shared by its three threads. A `ResultMessage` contains the task ID, worker process PID, logical thread ID, result, and completion status. A process-local mutex serializes writes from threads in the same process.

`write_full()` and `read_result()` handle partial transfers and retry after `EINTR`. The reader distinguishes clean EOF from an incomplete message. The program ignores `SIGPIPE`, closes unused pipe ends in each process, and closes the remaining descriptors after collection.

The main process checks that each result came from the expected worker PID, has a valid thread ID and task ID, reports success, and equals the square of that task’s submitted data. It counts each task ID in a `seen` array to identify duplicates and missing tasks. It also verifies the shared task statuses, completed count, empty queue, thread counters, and child exit statuses.

## Task Workflow

1. The parent enqueues a task and posts `available_tasks`.
2. A worker thread obtains a task permit and removes the oldest task under the mutex.
3. It returns a queue-slot permit and calculates the square outside the mutex.
4. It marks the task complete and increments the shared completion count under the mutex.
5. It sends a structured result through its worker process’s pipe.
6. After all tasks are submitted, shutdown permits allow idle workers to wake and exit once the queue is empty.
7. The parent reads all pipe messages, verifies the results, and uses `waitpid()` to collect both processes.

## Cleanup

After threads finish and child processes are collected, each worker destroys its process-local result mutex, closes its result-pipe descriptor, closes its semaphore handles, and unmaps shared memory. The parent closes pipe descriptors, closes and unlinks both named semaphores, destroys the mutex, unmaps the shared memory, and unlinks the shared-memory object.

## Build and Run

From the project root, on Linux or macOS:

```bash
make final
```

```bash
./bin/final/mini_os
```

To compile it by hand instead (on Linux add `-lrt`):

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -pthread Final_Integration/mini_os.c -o bin/final/mini_os
```

## Observed Test Results

The source compiles without warnings on Ubuntu WSL and on macOS. Five runs on each completed successfully. Each reported:

- 10 tasks submitted and 10 completed.
- 10 results received through the pipes.
- Zero duplicate results and zero missing task IDs.
- Both worker processes completed with exit code 0 and were collected.
- Six worker threads created and six joined.
- An empty queue and overall status `PASSED`.

All six threads processed tasks in the initial observed run. Across the five repeated runs, task distribution varied with scheduling; four to six distinct threads processed tasks. The program does not enforce equal distribution. No `/dev/shm/alanaos_final_*` objects remained after the runs, and the recorded child PIDs were no longer present after collection.

## Limitations and Untested Error Scenarios

The observed runs covered normal execution. Fork failure, `execvp()` failure, thread creation or join failure, shared-memory and pipe failures, signals during I/O, and partial reads or writes were not forced during testing. The source contains handling for these conditions, but those branches were not validated by fault injection. No race detector or sanitizer was run. Thread assignment is intentionally left to normal scheduling, so the number of threads that receive tasks can vary.

## Viva Questions and Answers

1. **What does `fork()` do?** It creates a child process that initially continues from the parent’s program state.
2. **Why does the child call `execvp()`?** It replaces the child’s program image with worker mode from the same executable.
3. **Does `execvp()` change the process ID?** No. The worker checks that its PID is preserved across the call.
4. **Why is shared memory used?** It lets the main and worker processes access the same queue and synchronization objects.
5. **What makes the queue FIFO?** Tasks are inserted at `rear` and removed from `front`.
6. **Why is the mutex process-shared?** Threads in different processes must coordinate access to the same shared queue and counters.
7. **What does `available_tasks` count?** It provides wakeup permits for queued work and shutdown.
8. **What does `available_slots` count?** It limits enqueueing to the queue’s free capacity.
9. **Why is task calculation outside the queue mutex?** Other workers can remove tasks while one worker calculates.
10. **Why does each process need a result mutex?** Its threads write through the same pipe, and the mutex keeps their message writes serialized.
11. **How does the parent detect duplicate results?** It counts received messages for each task ID.
12. **How does `waitpid()` help?** It collects child exit status and reaps the child process.
13. **How are signal-terminated children identified?** The parent checks `WIFSIGNALED()` and records `WTERMSIG()`.
14. **What prevents a worker from exiting while tasks remain?** It checks the queue under the mutex and exits only when the queue is empty and shutdown is set.
15. **Why can thread-to-task assignment change between runs?** The operating system schedules runnable threads nondeterministically.

