# Phase 2 – Task 04: Mutex and Semaphore

## Objective

This program demonstrates two kinds of thread synchronization. A mutex protects a shared counter from lost updates, while a semaphore limits how many worker threads may use a resource at the same time.

## Shared Resources

The program creates four worker threads. They share:

- `shared_counter`, which each worker increments 1,000 times.
- `shared_resource`, a read-only array containing `4, 8, 15, 16, 23, 42`.
- Counters that record the number and peak number of current resource users.

The expected final counter is `4 × 1,000 = 4,000`.

## Mutex Protection

`shared_mutex` protects each change to `shared_counter`. A worker calls `lock_shared_data()`, increments the counter, and then calls `unlock_shared_data()`. The same mutex protects the resource-user counters. Only one thread can hold a mutex at a time, so two counter increments cannot overwrite each other.

`pthread_mutex_lock()` acquires the mutex. If another thread already owns it, the caller waits. `pthread_mutex_unlock()` releases it so another thread can enter the protected section. The program checks the return codes from these operations.

## Semaphore Limit

`resource_semaphore` is initialized to `RESOURCE_LIMIT`, which is 2. A worker must successfully call `sem_wait()` before using the resource. After the resource work, it calls `sem_post()` to return its permit. Therefore, at most two workers can be using the limited resource at once.

The semaphore wait retries if interrupted by `EINTR`. The program holds a semaphore permit while it calculates a checksum of the shared array. The checksum is `108`. The mutex is used briefly to update the active-user and peak-user counters; the semaphore, rather than that mutex, controls simultaneous resource use.

`sem_wait()` takes one available permit, waiting if none is available. `sem_post()` returns a permit and can wake a waiting thread. The program also checks the semaphore initialization and destruction calls.

## Program Workflow

1. The main thread initializes the mutex and a semaphore with two permits.
2. It attempts to create four worker threads.
3. Each created worker performs 1,000 mutex-protected counter increments.
4. Each worker waits for a semaphore permit, reads the shared array to calculate its checksum, updates resource-use counters, and returns the permit.
5. The main thread joins every successfully created worker and checks its completion flag.
6. It reports the final counter and peak simultaneous resource users, checks the final conditions, and destroys the semaphore and mutex.

The order of worker messages and the measured peak depend on scheduling. The program requires the peak to stay at or below two; it does not require both permits to be used at the same time.

## Build and Run

From the project root:

```bash
gcc -Wall -Wextra -std=c11 Phase_2/Tasks/task_04_mutex_semaphore.c -o /tmp/task_04_mutex_semaphore -pthread
/tmp/task_04_mutex_semaphore
```

## Expected Output

Worker start, resource-use, and finish messages may appear in different orders. Each resource-use message reports no more than `2` active users and a checksum of `108`. A successful run ends with output similar to:

```text
[Main] Final counter: 4000 (expected 4000).
[Main] Peak simultaneous resource users: 1/2.
```

The peak may also be `2/2`; the exact value depends on scheduling. This document describes the output expected from the source and does not record a new test run.

## Viva Questions and Answers

1. **What is a race condition?** Two or more threads access shared data at overlapping times and the result depends on their timing.
2. **Why does this program need a mutex?** It protects the shared counter and resource-use counters from simultaneous updates.
3. **What does `pthread_mutex_lock()` do?** It gives the calling thread exclusive access to the protected section.
4. **What does `pthread_mutex_unlock()` do?** It releases the mutex for another thread.
5. **What is a semaphore?** A synchronization object that keeps a count of available permits.
6. **Why is the semaphore initialized to two?** The program allows at most two workers to use the limited resource simultaneously.
7. **What happens when a thread calls `sem_wait()` and no permits remain?** The thread waits until another thread posts a permit.
8. **Why must a successful wait be paired with `sem_post()`?** Posting returns the permit so another worker can proceed.
9. **Does the semaphore protect the counter increments?** No. The mutex protects the counter; the semaphore limits resource users.
10. **Why can the peak be less than two?** The operating system may schedule the workers so their resource-use sections do not overlap.
11. **What is the expected counter value?** `4000`, because four workers each make 1,000 increments.
12. **What does `pthread_join()` do?** It makes the main thread wait for a worker thread to finish.

