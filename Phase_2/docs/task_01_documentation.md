# Phase 2 — Task 01: Shared Task Queue

## 1. Objective

This standalone program implements and tests a fixed-capacity circular FIFO queue for tasks. The queue stores task IDs, names, priorities, and statuses. Priority is metadata only; insertion and removal always follow FIFO order.

## 2. What is a Task Queue?

A task queue is a data structure that holds tasks until a worker is ready to process them. A producer adds tasks, and a consumer removes them. This task demonstrates the queue data structure in one process. Later work can put the fixed-layout queue structure in shared memory and add synchronization around its operations.

## 3. FIFO

FIFO means “First In, First Out.” The task inserted earliest is the first task removed. The queue never sorts by priority. A high-priority task inserted later stays behind older tasks until they are removed.

## 4. Circular Queue

A circular queue uses a fixed array as if its last position were connected back to its first position. When a task is removed, the front advances. When a task is inserted, the rear advances. Both indices wrap using modulo the capacity, so freed array positions can be reused without shifting the remaining tasks.

The queue tracks `front`, `rear`, and `count`. `count` distinguishes empty from full, while the indices identify the next item to remove and the most recently inserted item.

## 5. Task and queue structures

`Task` contains:

- `task_id`: a positive identifier unique among currently queued tasks.
- `task_name`: a fixed-size task name.
- `priority`: integer metadata displayed with the task.
- `status`: one of `PENDING`, `RUNNING`, `COMPLETED`, or `FAILED`.

`TaskQueue` contains an array of 10 tasks, `front`, `rear`, `count`, and cumulative `total_inserted`/`total_removed` counters. It has no dynamically allocated memory or process-local pointers, so its core layout can be placed in shared memory later. This standalone program does not create shared memory or add synchronization.

## 6. Queue operations and return values

| Function | Behavior | Return values |
|---|---|---|
| `initialize_queue()` | Resets indices, count, counters, and task slots. | `QUEUE_OK`; invalid pointer gives `QUEUE_INVALID_ARGUMENT`. |
| `is_empty()` | Checks whether count is zero. | 1 empty, 0 not empty, negative on invalid/corrupt queue. |
| `is_full()` | Checks whether count equals capacity. | 1 full, 0 not full, negative on invalid/corrupt queue. |
| `enqueue()` | Adds a valid task at the rear. | `QUEUE_OK`, `QUEUE_FULL`, `QUEUE_DUPLICATE_ID`, `QUEUE_INVALID_ARGUMENT`, or `QUEUE_COUNTER_OVERFLOW`. |
| `dequeue()` | Copies out and removes the front task. | `QUEUE_OK`, `QUEUE_EMPTY`, `QUEUE_INVALID_ARGUMENT`, or `QUEUE_COUNTER_OVERFLOW`. |
| `peek()` | Copies the front task without removing it. | `QUEUE_OK`, `QUEUE_EMPTY`, or `QUEUE_INVALID_ARGUMENT`. |
| `display_queue()` | Prints queued tasks from front to rear. | `QUEUE_OK` or `QUEUE_INVALID_ARGUMENT`. |
| `update_task_status()` | Changes the status for a task currently in the queue. | `QUEUE_OK`, `QUEUE_NOT_FOUND`, or `QUEUE_INVALID_ARGUMENT`. |
| `get_queue_size()` | Returns the current number of tasks. | Size from 0 to 10, or negative on invalid/corrupt queue. |
| `clear_queue()` | Removes all active items and resets indices. | `QUEUE_OK` or `QUEUE_INVALID_ARGUMENT`. Lifetime counters remain cumulative. |

The implementation checks queue invariants and task inputs. It rejects duplicate IDs while an ID is already queued. Once that task has been removed, the ID can be used again.

## 7. Queue overflow and underflow

- **Overflow:** inserting into a full queue returns `QUEUE_FULL`. It does not modify the array, indices, count, or insertion total.
- **Underflow:** removing or peeking at an empty queue returns `QUEUE_EMPTY`; no array element is read and no counter changes.

## 8. Task status and priority

New demo tasks start with status `PENDING`. `update_task_status()` searches the active circular range by task ID and updates that record. Priority is printed for inspection only. The queue does not select or dequeue tasks based on priority.

## 9. Function-by-function explanation

- `task_status_name()` converts a status enum to a readable label.
- `valid_task_status()` checks status enum values.
- `queue_is_valid()` verifies index/count invariants before operations.
- `valid_task()` checks task ID, name termination, and status.
- `initialize_queue()` creates the empty state (`front = 0`, `rear = -1`, `count = 0`).
- `is_empty()` and `is_full()` check queue boundaries.
- `enqueue()` rejects invalid, duplicate, and overflow cases; otherwise it advances `rear` circularly and copies the task.
- `dequeue()` copies the oldest task, advances `front`, and increments the removal total. When the queue becomes empty, it resets its indices.
- `peek()` copies the oldest task without changing queue state.
- `display_queue()` walks `count` items from `front` using circular indexing.
- `update_task_status()` changes a queued task's status without changing its FIFO position.
- `get_queue_size()` returns the active item count.
- `clear_queue()` clears active tasks and indices while keeping lifetime insert/remove totals.
- `make_task()` builds the demo's fixed-size task records.
- `report_test()` prints and counts each executed check.
- `display_statistics()` prints inserted/removed totals, size, and free capacity.
- `main()` runs the overflow, underflow, FIFO, wraparound, reuse, status, statistics, and clear tests.

## 10. Compilation and execution

Run from the repository root on Ubuntu/Linux:

```bash
gcc -Wall -Wextra -std=c11 Phase_2/Tasks/task_01_shared_task_queue.c -o task_01_queue
./task_01_queue
```

## 11. Expected output

The program reports each test and displays the queue in FIFO order after wraparound. The important results are that the first three removed IDs are 1, 2, and 3; after wraparound the remaining IDs are 4 through 13; overflow and underflow are handled; and all tests pass.

```text
[TEST 01] initialize empty queue                  PASS
[TEST 02] enqueue valid tasks as PENDING           PASS
[TEST 03] reject duplicate active task ID          PASS
[TEST 04] fill queue to capacity 10                PASS
[TEST 05] reject overflow without overwriting tasks PASS
[TEST 06] peek front without removing it           PASS
[TEST 07] update and inspect task status           PASS
[TEST 08] dequeue original tasks in FIFO order     PASS
[TEST 09] wrap rear and reuse freed slots           PASS
[QUEUE] 10 task(s), FIFO order (front to rear):
  TASK ID TASK NAME                    PRIORITY  STATUS
  4       validate records             5         PENDING
  ...     ...                          ...       ...
  13      publish metrics              4         PENDING
[TEST SUMMARY] Passed: 14/14 | Failed: 0
```

## 12. Test record

**Date:** 2026-12-17. The requested build and execution were run in Ubuntu WSL.

Compilation command:

```bash
gcc -Wall -Wextra -std=c11 Phase_2/Tasks/task_01_shared_task_queue.c -o task_01_queue
```

**Compilation: PASSED.** The compiler emitted no warnings or errors and exited with status 0.

Execution command:

```bash
./task_01_queue
```

**Execution: PASSED.** The program exited with status 0 and reported 14/14 checks passed.

| Test | Objective | Expected result | Actual result | Status |
|---|---|---|---|---|
| Queue initialization | Start from an empty, valid queue. | Size 0, front 0, rear -1, no full flag. | Initialization check passed. | PASS |
| Successful enqueue | Add tasks with unique IDs and PENDING status. | Ten tasks inserted; insertion total 10. | Ten valid tasks were enqueued. | PASS |
| Duplicate ID | Reject a duplicate currently queued ID. | Duplicate returns `QUEUE_DUPLICATE_ID` without changing size/counter. | Duplicate ID rejected; size remained 5 and inserted total remained 5 at that check. | PASS |
| Queue full and overflow | Fill all 10 slots, then try task 11. | Overflow returns `QUEUE_FULL` without overwriting entries. | Queue remained full; front task 1, rear index 9, count 10. | PASS |
| Peek | Inspect the front without removing it. | Front remains task 1 and size is unchanged. | Peek returned task 1 and count did not change. | PASS |
| Status update | Set task 1 to RUNNING. | Peek shows task 1 with RUNNING status. | Status update and readback passed. | PASS |
| FIFO dequeue | Remove the first three tasks. | IDs are 1, 2, 3 in order. | IDs 1, 2, 3 were removed in that order. | PASS |
| Circular wrap/reuse | Enqueue three new tasks after freeing three positions. | Rear wraps from 9 to 2; queue returns to size 10. | Tasks 11–13 reused the freed positions; front 3, rear 2, size 10. | PASS |
| Display | Print a wrapped queue in logical order. | Display starts at front and proceeds FIFO. | Display showed IDs 4–13 in insertion order, despite priorities. | PASS |
| FIFO after wrap | Drain the wrapped queue. | IDs 4–13 are removed in order. | All ten IDs matched 4 through 13. | PASS |
| Underflow | Dequeue and peek after draining. | Both return `QUEUE_EMPTY` safely. | Empty dequeue and peek checks passed. | PASS |
| Statistics | Check totals after the FIFO drain. | Inserted 13, removed 13, size 0, capacity 10. | `Total inserted: 13`, `Total removed: 13`, `Current size: 0`, `Available capacity: 10`. | PASS |
| Clear | Clear three active tasks. | Active queue empties; lifetime counters remain cumulative. | Queue empty, size 0, inserted 16, removed 13, capacity 10. | PASS |

Actual summary output:

```text
[TEST SUMMARY] Passed: 14/14 | Failed: 0
[STATS] Total inserted: 13 | Total removed: 13 | Current size: 0 | Available capacity: 10
[STATS] Total inserted: 16 | Total removed: 13 | Current size: 0 | Available capacity: 10
```

## Viva questions and answers

1. **What is a task queue?**  
   It stores tasks until they are ready to be removed and processed.

2. **What does FIFO mean?**  
   First In, First Out: the oldest inserted task is removed first.

3. **What is a circular queue?**  
   It is a fixed-array queue whose indices wrap back to the beginning.

4. **Why use `front`?**  
   It points to the next task that will be removed.

5. **Why use `rear`?**  
   It points to the most recently inserted task.

6. **Why does the queue also keep `count`?**  
   It distinguishes empty and full states and reports the current size.

7. **What is enqueue?**  
   It adds a new task at the rear of the queue.

8. **What is dequeue?**  
   It removes and returns the oldest task at the front.

9. **What is queue overflow?**  
   It is an attempt to add an item when all 10 slots are occupied.

10. **What is queue underflow?**  
    It is an attempt to remove or inspect an item when the queue is empty.

11. **What does `peek()` do?**  
    It returns a copy of the front task without removing it.

12. **How does wraparound work?**  
    The index advances modulo the capacity, so it returns to slot zero after slot nine.

13. **Why is priority stored?**  
    It is task metadata that later parts of the project can inspect; this queue still uses FIFO order.

14. **What does `update_task_status()` change?**  
    It updates the status field of a task that is currently queued.

15. **Which task statuses are defined?**  
    `PENDING`, `RUNNING`, `COMPLETED`, and `FAILED`.

16. **What happens to freed slots?**  
    The rear wraps around and can reuse them for later tasks.

17. **Does `clear_queue()` increment the removed counter?**  
    No. It clears active entries; the counter records tasks removed with `dequeue()`.

18. **Why does the queue reject a duplicate active task ID?**  
    It prevents two queued records from being confused as the same task.

19. **Does this task use a mutex or semaphore?**  
    No. It is a standalone data-structure demonstration without synchronization.

20. **Why can the queue structure later be placed in shared memory?**  
    It uses fixed arrays and scalar fields, with no dynamically allocated or process-local pointers inside the structure.
