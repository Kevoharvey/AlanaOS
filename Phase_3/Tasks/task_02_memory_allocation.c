/* Task 02: Track memory allocation for tasks using malloc() and free(). */
#include <stdio.h>
#include <stdlib.h>

enum { TASK_COUNT = 10, TASK_NAME_LENGTH = 32 };

typedef enum {
    TASK_PENDING,
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED
} TaskStatus;

typedef struct {
    int task_id;
    int data;
    TaskStatus status;
    char name[TASK_NAME_LENGTH];
} Task;

typedef struct {
    Task *tasks[TASK_COUNT];
    size_t allocated;
    size_t freed;
    size_t peak;
} MemoryTracker;

static int track_task(MemoryTracker *memory, const Task *task)
{
    int id = task->task_id;
    if (id < 1 || id > TASK_COUNT || memory->tasks[id - 1] != NULL) {
        return 0;
    }

    Task *copy = malloc(sizeof(Task));
    if (copy == NULL) {
        perror("malloc");
        return 0;
    }

    *copy = *task;
    memory->tasks[id - 1] = copy;
    memory->allocated += sizeof(Task);
    size_t current = memory->allocated - memory->freed;
    if (current > memory->peak) {
        memory->peak = current;
    }
    printf("[Allocate] Task %2d | In use: %zu bytes\n", id, current);
    return 1;
}

static int release_task(MemoryTracker *memory, int id)
{
    if (id < 1 || id > TASK_COUNT || memory->tasks[id - 1] == NULL) {
        return 0;
    }

    free(memory->tasks[id - 1]);
    memory->tasks[id - 1] = NULL;
    memory->freed += sizeof(Task);
    printf("[Free]     Task %2d | In use: %zu bytes\n", id,
           memory->allocated - memory->freed);
    return 1;
}

int main(void)
{
    MemoryTracker memory = {0};
    int submitted = 0;

    puts("=== AlanaOS Task Memory Tracker ===");
    for (int id = 1; id <= TASK_COUNT; ++id) {
        Task task = {.task_id = id, .data = 1000000 + id, .status = TASK_PENDING};
        snprintf(task.name, sizeof(task.name), "square task %d", id);
        if (!track_task(&memory, &task)) {
            fprintf(stderr, "Could not track task %d.\n", id);
            break;
        }
        ++submitted;
    }

    for (int id = 1; id <= submitted; ++id) {
        Task *task = memory.tasks[id - 1];
        task->status = TASK_RUNNING;
        long long result = (long long)task->data * task->data;
        task->status = TASK_COMPLETED;
        printf("[Result]   %s = %lld\n", task->name, result);
        release_task(&memory, id);
    }

    size_t remaining = memory.allocated - memory.freed;
    puts("\n=== Task Memory Summary ===");
    printf("Tasks tracked:   %d/%d\n", submitted, TASK_COUNT);
    printf("Total allocated: %zu bytes\n", memory.allocated);
    printf("Total freed:     %zu bytes\n", memory.freed);
    printf("Peak usage:      %zu bytes\n", memory.peak);
    printf("Still allocated: %zu bytes\n", remaining);

    return submitted == TASK_COUNT && remaining == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
