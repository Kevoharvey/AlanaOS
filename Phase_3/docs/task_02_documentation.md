# Phase 3 – Task 02: Memory Allocation Tracking

<!-- Document task_02_memory_allocation.c here. -->
## Phase 3 - Memory Allocation Tracker

The AlanaOS memory tracker records how many bytes the program allocates and frees for task copies. It also reports the highest number of bytes in use at one time and how many bytes remain allocated when the program ends.

The standalone program in `memory_tracker.c` runs 10 tasks in sequence. Each task squares a number. The tracker counts only the memory requested for the task copies.

### Data structures

- `Task` stores the task ID, input number, status and name.
- `MemoryTracker` stores a pointer to each active task and three byte counters. The counters are `allocated`, `freed` and `peak`.

### How it works

1. `main()` initializes the tracker with empty slots and zero counters.
2. The first loop creates 10 pending tasks and calls `track_task()` for each one.
3. `track_task()` uses `malloc(sizeof(Task))` to reserve space for a copy. It copies the task with `*copy = *task` and stores the pointer at index `id - 1`. Task 1 goes into slot 0.
4. The tracker adds `sizeof(Task)` to `allocated`. It calculates current usage as `allocated - freed` and updates `peak` if usage reaches a new high.
5. The second loop marks each task as running, squares its input using `long long`, marks it as completed and prints the result.
6. After each result, `release_task()` calls `free()`, sets the slot to `NULL` and adds `sizeof(Task)` to `freed`.

### Error handling

- Both functions reject task IDs outside the range 1 to 10.
- `track_task()` rejects an ID if its slot is already occupied.
- `release_task()` rejects an empty slot to prevent freeing the same copy twice.
- If allocation fails, the program stops adding tasks. It still processes and frees the copies it has already stored.

### How to run

Open a terminal in the folder containing `memory_tracker.c` and run these commands on Linux.

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic memory_tracker.c -o memory_tracker
./memory_tracker
```

### Example output

The program prints each allocation, calculation and release. The final summary from a successful run looks like this.

```text
=== Task Memory Summary ===
Tasks tracked:   10/10
Total allocated: 440 bytes
Total freed:     440 bytes
Peak usage:      440 bytes
Still allocated: 0 bytes
```

In this run, each task copy took 44 bytes. All 10 copies existed before the first release, so peak usage was 440 bytes. Releasing the first copy reduced usage to 396 bytes. Releasing the last copy brought it down to zero.

The size of `Task` can vary by platform. The program returns `EXIT_SUCCESS` only when it tracks all 10 tasks and finishes with zero tracked bytes remaining. Otherwise, it returns `EXIT_FAILURE`.
