/* Task 01: Implement FCFS, SJF, or Round Robin for task scheduling. */
#include <stdio.h>
#include <stdlib.h>

enum { TASK_COUNT = 5, QUANTUM = 2, NOT_STARTED = -1 };

typedef enum {
    FCFS,       /* Run the task that arrived first until it finishes. */
    SJF,        /* Run the shortest ready task until it finishes. */
    ROUND_ROBIN /* Run each ready task for at most QUANTUM time units. */
} Algorithm;

typedef struct {
    int task_id;
    int arrival;
    int burst; /* CPU time the task needs. */
    int remaining;
    int start; /* When it first got the CPU. */
    int finish;
} Task;

typedef struct {
    int tasks[TASK_COUNT]; /* Task indexes, in the order they joined. */
    int count;
} ReadyQueue;

typedef struct {
    int wait;
    int turnaround;
    int response;
} Totals;

static const char *algorithm_name(Algorithm algorithm)
{
    switch (algorithm) {
        case FCFS: return "FCFS";
        case SJF: return "SJF";
        default: return "Round Robin";
    }
}

/* Adds every task that has arrived by now. Tasks are sorted by arrival time. */
static void add_arrivals(ReadyQueue *ready, const Task tasks[], int *arrived, int now)
{
    while (*arrived < TASK_COUNT && tasks[*arrived].arrival <= now) {
        ready->tasks[ready->count++] = (*arrived)++;
    }
}

/* Removes and returns the next task to run. SJF is the only one that looks past the front. */
static int take_next(ReadyQueue *ready, const Task tasks[], Algorithm algorithm)
{
    int position = 0;
    if (algorithm == SJF) {
        for (int i = 1; i < ready->count; ++i) {
            if (tasks[ready->tasks[i]].burst < tasks[ready->tasks[position]].burst) {
                position = i;
            }
        }
    }

    int next = ready->tasks[position];
    --ready->count;
    for (int i = position; i < ready->count; ++i) {
        ready->tasks[i] = ready->tasks[i + 1];
    }
    return next;
}

/* Prints the times for each task and returns their totals. */
static Totals report(const Task tasks[])
{
    Totals totals = {0};

    puts("Task | Arrival | Burst | Finish | Wait | Turnaround | Response");
    for (int i = 0; i < TASK_COUNT; ++i) {
        const Task *task = &tasks[i];
        int turnaround = task->finish - task->arrival;
        int wait = turnaround - task->burst;
        int response = task->start - task->arrival;

        printf("%4d | %7d | %5d | %6d | %4d | %10d | %8d\n", task->task_id,
               task->arrival, task->burst, task->finish, wait, turnaround, response);
        totals.wait += wait;
        totals.turnaround += turnaround;
        totals.response += response;
    }
    return totals;
}

/* Runs a copy of the tasks on one simulated CPU until all of them finish. */
static Totals simulate(Algorithm algorithm, const Task original[])
{
    Task tasks[TASK_COUNT];
    ReadyQueue ready = {0};
    int arrived = 0, finished = 0, now = 0;

    for (int i = 0; i < TASK_COUNT; ++i) {
        tasks[i] = original[i];
        tasks[i].remaining = tasks[i].burst;
        tasks[i].start = NOT_STARTED;
    }

    printf("\n--- %s ---\n", algorithm_name(algorithm));
    while (finished < TASK_COUNT) {
        add_arrivals(&ready, tasks, &arrived, now);
        if (ready.count == 0) {
            now = tasks[arrived].arrival; /* The CPU is idle until the next arrival. */
            continue;
        }

        int index = take_next(&ready, tasks, algorithm);
        Task *task = &tasks[index];
        int slice = task->remaining;
        if (algorithm == ROUND_ROBIN && slice > QUANTUM) {
            slice = QUANTUM;
        }
        if (task->start == NOT_STARTED) {
            task->start = now;
        }

        printf("Time %2d to %2d | Task %d | ", now, now + slice, task->task_id);
        now += slice;
        task->remaining -= slice;

        /* Tasks that arrived during this slice join ahead of the one that just ran. */
        add_arrivals(&ready, tasks, &arrived, now);
        if (task->remaining == 0) {
            task->finish = now;
            ++finished;
            puts("finished");
        } else {
            ready.tasks[ready.count++] = index;
            printf("%d left, back to the queue\n", task->remaining);
        }
    }
    return report(tasks);
}

int main(void)
{
    /* Must stay sorted by arrival time. */
    const Task tasks[TASK_COUNT] = {
        {.task_id = 1, .arrival = 0, .burst = 7},
        {.task_id = 2, .arrival = 1, .burst = 4},
        {.task_id = 3, .arrival = 2, .burst = 1},
        {.task_id = 4, .arrival = 3, .burst = 3},
        {.task_id = 5, .arrival = 4, .burst = 2},
    };
    /* Known correct total wait and response times for these tasks and this quantum. */
    const int expected_wait[] = {35, 28, 35};
    const int expected_response[] = {35, 28, 12};
    Totals totals[3];
    int correct = 1;

    puts("=== AlanaOS Task Scheduler ===");
    printf("Tasks: %d | Round Robin quantum: %d\n", TASK_COUNT, QUANTUM);

    for (int i = FCFS; i <= ROUND_ROBIN; ++i) {
        totals[i] = simulate((Algorithm)i, tasks);
        correct = correct && totals[i].wait == expected_wait[i] &&
                  totals[i].response == expected_response[i];
    }

    puts("\n=== Scheduling Summary (averages) ===");
    for (int i = FCFS; i <= ROUND_ROBIN; ++i) {
        printf("%-11s | Wait %.1f | Turnaround %.1f | Response %.1f\n",
               algorithm_name((Algorithm)i), (double)totals[i].wait / TASK_COUNT,
               (double)totals[i].turnaround / TASK_COUNT,
               (double)totals[i].response / TASK_COUNT);
    }

    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
}
