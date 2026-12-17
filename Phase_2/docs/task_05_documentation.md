# Phase 2 – Task 05: Worker Synchronization

## Objective

This program demonstrates the producer-consumer pattern with one main-thread producer and four worker-thread consumers. The producer places ten tasks in a circular FIFO queue. Workers remove and process them safely.

## Producer-Consumer Design

The `Task` structure stores a task ID and input data. The `TaskQueue` contains ten task slots and the `front`, `rear`, and `count` fields needed for a circular queue. The producer assigns IDs and data values from 1 through 10. Each worker calculates the square of a task's data.

The main thread creates the worker threads before adding tasks. It inserts each task using `enqueue()` and signals the shared condition variable. Workers remove tasks using `dequeue()`. Since each removal advances the front index and decreases the queue count, the oldest queued task is selected first.

## Mutex and Condition Variable

`queue_mutex` protects the queue, `shutdown_workers`, and `completed_tasks`. Both producer insertion and worker removal happen while holding this mutex. Workers release the mutex before calculating the square, then lock it again to update the completed-task counter. This keeps the critical section short and prevents task execution from blocking other queue operations.

`queue_condition` lets a worker sleep when there is no task to take. The worker checks the predicate in a `while` loop:

```c
while (task_queue.count == 0 && !shutdown_workers) {
    pthread_cond_wait(&queue_condition, &queue_mutex);
}
```

`pthread_cond_wait()` releases the mutex while the worker waits and reacquires it before returning. The loop checks the condition again after waking, including after a spurious wakeup.

## Shutdown and Task Completion

After adding the ten tasks, the main thread locks the mutex, sets `shutdown_workers`, broadcasts the condition, and unlocks. A worker exits only when both conditions are true: the queue is empty and shutdown has been requested. If tasks remain, it continues dequeuing them even though shutdown is set.

The queue operations are protected by one mutex. Therefore, two workers cannot remove the same queue entry. Every successful enqueue creates one entry, and a successful dequeue removes that entry once. The program checks that the final completed count is 10 and the queue is empty. It does not keep a separate per-task result ledger; exact-once behavior follows from the protected FIFO operations.

## Program Workflow

1. The main thread initializes the queue, mutex, and condition variable.
2. It attempts to create four workers and records which creations succeeded.
3. The main thread enqueues tasks 1 through 10, signaling after each insertion.
4. Workers wait while the queue is empty and shutdown has not been requested.
5. Each worker removes a task under the mutex, calculates its square outside the mutex, then increments the completed counter under the mutex.
6. The producer announces shutdown with a broadcast after submitting all tasks.
7. The main thread joins all successfully created workers, checks the completed count and empty queue, then destroys the synchronization objects.

## Build and Run

From the project root:

```bash
gcc -Wall -Wextra -std=c11 Phase_2/Tasks/task_05_worker_synchronization.c -o /tmp/task_05_worker_synchronization -pthread
/tmp/task_05_worker_synchronization
```

## Expected Output

Workers may process tasks in different orders. The task data equals its ID, so task 1 produces 1, task 2 produces 4, and task 10 produces 100. A successful run ends with:

```text
[Main] Completed tasks: 10/10.
```

The worker assignment and line order depend on thread scheduling. This is expected output based on the source, not a new test result.

## Viva Questions and Answers

1. **What does producer-consumer mean?** One part creates work and another part takes and processes that work.
2. **Who is the producer here?** The main thread.
3. **Who are the consumers?** The four worker threads.
4. **What does FIFO mean?** First In, First Out; the oldest queued task is removed first.
5. **Why is the queue circular?** The front and rear indexes wrap around and reuse freed array positions.
6. **Why does the queue need a mutex?** It ensures only one thread changes or reads shared queue state at a time.
7. **Why does a worker use `pthread_cond_wait()`?** It sleeps instead of repeatedly checking an empty queue.
8. **Why is the wait condition in a `while` loop?** A wakeup does not guarantee a task is available, so the predicate must be checked again.
9. **What does `pthread_cond_signal()` do?** It wakes one thread waiting on the condition variable.
10. **What does `pthread_cond_broadcast()` do?** It wakes all threads waiting on that condition variable.
11. **Why do workers execute tasks outside the mutex?** Other workers and the producer can access the queue while a task is being calculated.
12. **When may a worker exit?** Only when shutdown is set and the queue is empty.
13. **How does the program check completion?** It checks that ten tasks completed and the queue count is zero.
14. **Does this standalone program use processes or semaphores?** No. It uses pthreads, one mutex, and one condition variable.

