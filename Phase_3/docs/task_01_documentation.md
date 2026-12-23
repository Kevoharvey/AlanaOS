# Phase 3 – Task 01: Task Scheduling

When several tasks are ready but there is only one CPU, the scheduler decides which one runs next.

The program in `task_01_task_scheduling.c` runs the same 5 tasks through three algorithms and compares the results:

| Algorithm | Type | Which task runs next | How long it runs |
| --- | --- | --- | --- |
| **FCFS** (first come, first served) | Non-preemptive | The one that arrived first | Until it finishes |
| **SJF** (shortest job first) | Non-preemptive | The ready task with the shortest burst | Until it finishes |
| **Round Robin** | Preemptive | The one at the front of the queue | At most 2 time units (the quantum) |

This is a simulation. Time is a counter, and no real processes are created.

### Preemptive or not, and why

A preemptive scheduler can take the CPU away from a running task. A non-preemptive one waits until the task finishes.

- **FCFS** is non-preemptive by definition: tasks run in arrival order without interruption. It is the simplest scheduler, so it serves as the baseline.
- **SJF** can work either way. The non-preemptive version was chosen so that the only difference from FCFS is the order of the tasks. The preemptive version (shortest remaining time first) would cut the average wait to 3.6 for these tasks, but it has to compare tasks again at every arrival.
- **Round Robin** is preemptive by definition: a task loses the CPU when its quantum ends. A quantum of 2 lets every task start early without switching after every time unit.

### Data structures

- `Algorithm` selects `FCFS`, `SJF` or `ROUND_ROBIN`.
- `Task` stores the ID, arrival time, burst (CPU time needed), remaining time, start time and finish time.
- `ReadyQueue` stores the indexes of the waiting tasks, in the order they joined.
- `Totals` stores the total wait, turnaround and response times for one algorithm.

### How it works

1. `main()` defines the tasks, sorted by arrival time, and calls `simulate()` once for each algorithm.
2. `simulate()` works on its own copy of the tasks, so every algorithm starts from the same data.
3. `add_arrivals()` puts each task that has arrived into the ready queue.
4. `take_next()` removes the next task. FCFS and Round Robin take the front one. SJF searches the queue for the shortest burst. If two are equal, the one that joined first wins.
5. The task runs. FCFS and SJF run it to the end. Round Robin stops it after 2 time units.
6. Tasks that arrived during that time join the queue. If the task that just ran is not finished, it goes to the back, behind them.
7. If no task is ready, the clock jumps to the next arrival.
8. `report()` prints the times for each task.

### Times measured

- **Turnaround** = finish − arrival
- **Wait** = turnaround − burst
- **Response** = first time on the CPU − arrival

### How to run

From the project root:

```bash
make bin/phase3/task_01_task_scheduling
./bin/phase3/task_01_task_scheduling
```

### Example output

These lines from the Round Robin run show a task that is stopped, followed later by one that finishes:

```text
Time  2 to  4 | Task 2 | 2 left, back to the queue
Time  4 to  5 | Task 3 | finished
```

The final summary is the same on every run:

```text
=== Scheduling Summary (averages) ===
FCFS        | Wait 7.0 | Turnaround 10.4 | Response 7.0
SJF         | Wait 5.6 | Turnaround 9.0 | Response 5.6
Round Robin | Wait 7.0 | Turnaround 10.4 | Response 2.4
```

- **FCFS** makes the short tasks wait behind task 1, which needs 7 time units. Task 3 needs only 1 but waits 9.
- **SJF** has the lowest average wait. Task 2 pays for it: shorter tasks keep going first, so it waits 12.
- **Round Robin** waits as long as FCFS on average here, but tasks get their first turn much sooner.

The program returns `EXIT_SUCCESS` only when the total wait and response times match the known correct values. If you change the tasks or the quantum, update `expected_wait` and `expected_response` in `main()` as well.
