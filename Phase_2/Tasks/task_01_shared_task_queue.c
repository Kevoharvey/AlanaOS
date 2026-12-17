#include <stdio.h>
#include <string.h>

#define QUEUE_CAPACITY 10
#define TASK_NAME_LENGTH 64

typedef enum {
    TASK_PENDING,
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED
} TaskStatus;

typedef struct {
    int task_id;
    char task_name[TASK_NAME_LENGTH];
    int priority;
    TaskStatus status;
} Task;

typedef struct {
    Task tasks[QUEUE_CAPACITY];
    int front;
    int rear;
    int count;
    unsigned long total_inserted;
    unsigned long total_removed;
} TaskQueue;

static const char *status_name(TaskStatus status)
{
    switch (status) {
    case TASK_PENDING:
        return "PENDING";
    case TASK_RUNNING:
        return "RUNNING";
    case TASK_COMPLETED:
        return "COMPLETED";
    case TASK_FAILED:
        return "FAILED";
    }
    return "UNKNOWN";
}

void initialize_queue(TaskQueue *queue)
{
    if (queue == NULL) {
        return;
    }

    memset(queue, 0, sizeof(*queue));
    queue->rear = QUEUE_CAPACITY - 1;
}

int is_empty(const TaskQueue *queue)
{
    return queue == NULL || queue->count == 0;
}

int is_full(const TaskQueue *queue)
{
    return queue != NULL && queue->count == QUEUE_CAPACITY;
}

int enqueue(TaskQueue *queue, Task task)
{
    if (queue == NULL || is_full(queue)) {
        return 0;
    }

    queue->rear = (queue->rear + 1) % QUEUE_CAPACITY;
    queue->tasks[queue->rear] = task;
    ++queue->count;
    ++queue->total_inserted;
    return 1;
}

int dequeue(TaskQueue *queue, Task *task)
{
    if (queue == NULL || task == NULL || is_empty(queue)) {
        return 0;
    }

    *task = queue->tasks[queue->front];
    queue->front = (queue->front + 1) % QUEUE_CAPACITY;
    --queue->count;
    ++queue->total_removed;
    return 1;
}

int peek(const TaskQueue *queue, Task *task)
{
    if (queue == NULL || task == NULL || is_empty(queue)) {
        return 0;
    }

    *task = queue->tasks[queue->front];
    return 1;
}

void display_queue(const TaskQueue *queue)
{
    if (queue == NULL || is_empty(queue)) {
        puts("[Queue] Empty.");
        return;
    }

    puts("[Queue] Tasks from front to rear:");
    for (int offset = 0; offset < queue->count; ++offset) {
        int index = (queue->front + offset) % QUEUE_CAPACITY;
        const Task *task = &queue->tasks[index];
        printf("  ID: %d | Name: %s | Priority: %d | Status: %s\n",
               task->task_id, task->task_name, task->priority,
               status_name(task->status));
    }
}

int update_task_status(TaskQueue *queue, int task_id, TaskStatus status)
{
    if (queue == NULL) {
        return 0;
    }

    for (int offset = 0; offset < queue->count; ++offset) {
        int index = (queue->front + offset) % QUEUE_CAPACITY;
        if (queue->tasks[index].task_id == task_id) {
            queue->tasks[index].status = status;
            return 1;
        }
    }
    return 0;
}

int get_queue_size(const TaskQueue *queue)
{
    return queue == NULL ? 0 : queue->count;
}

void clear_queue(TaskQueue *queue)
{
    if (queue == NULL) {
        return;
    }

    memset(queue->tasks, 0, sizeof(queue->tasks));
    queue->front = 0;
    queue->rear = QUEUE_CAPACITY - 1;
    queue->count = 0;
}

int main(void)
{
    const Task tasks[] = {
        {1, "read configuration", 2, TASK_PENDING},
        {2, "parse input batch", 3, TASK_PENDING},
        {3, "calculate checksum", 1, TASK_PENDING},
        {4, "validate records", 4, TASK_PENDING},
        {5, "write report", 2, TASK_PENDING},
        {6, "archive results", 3, TASK_PENDING},
        {7, "refresh search index", 1, TASK_PENDING},
        {8, "clean temporary data", 5, TASK_PENDING},
        {9, "send summary", 2, TASK_PENDING},
        {10, "verify output", 4, TASK_PENDING},
        {11, "load next dataset", 3, TASK_PENDING},
        {12, "compress results", 2, TASK_PENDING},
        {13, "publish metrics", 1, TASK_PENDING},
        {14, "check permissions", 4, TASK_PENDING},
        {15, "rotate logs", 3, TASK_PENDING}
    };
    TaskQueue queue;
    Task removed;

    initialize_queue(&queue);
    puts("=== AlanaOS Circular Task Queue ===");

    for (int index = 0; index < QUEUE_CAPACITY; ++index) {
        if (!enqueue(&queue, tasks[index])) {
            fprintf(stderr, "Could not enqueue task %d.\n",
                    tasks[index].task_id);
            return 1;
        }
        printf("[Queue] Added task %d: %s\n",
               tasks[index].task_id, tasks[index].task_name);
    }

    if (!is_full(&queue) || enqueue(&queue, tasks[10])) {
        fprintf(stderr, "Queue full check failed.\n");
        return 1;
    }
    puts("[Queue] Full. Task 11 was not added.");

    update_task_status(&queue, 2, TASK_RUNNING);
    display_queue(&queue);

    puts("[Queue] Removing the first three tasks:");
    for (int index = 0; index < 3; ++index) {
        if (!dequeue(&queue, &removed)) {
            fprintf(stderr, "Could not dequeue the next task.\n");
            return 1;
        }
        printf("  Removed task %d: %s\n",
               removed.task_id, removed.task_name);
    }

    puts("[Queue] Reusing freed positions after wraparound:");
    for (int index = 10; index < 13; ++index) {
        if (!enqueue(&queue, tasks[index])) {
            fprintf(stderr, "Could not enqueue task %d after wraparound.\n",
                    tasks[index].task_id);
            return 1;
        }
        printf("  Added task %d: %s\n",
               tasks[index].task_id, tasks[index].task_name);
    }
    display_queue(&queue);

    puts("[Queue] Removing remaining tasks in FIFO order:");
    while (dequeue(&queue, &removed)) {
        printf("  Removed task %d: %s\n",
               removed.task_id, removed.task_name);
    }

    if (!is_empty(&queue) || dequeue(&queue, &removed)) {
        fprintf(stderr, "Queue empty check failed.\n");
        return 1;
    }
    puts("[Queue] Empty. No task can be removed.");

    printf("[Queue] Inserted: %lu | Removed: %lu | Size: %d | Available: %d\n",
           queue.total_inserted, queue.total_removed,
           get_queue_size(&queue),
           QUEUE_CAPACITY - get_queue_size(&queue));

    enqueue(&queue, tasks[13]);
    enqueue(&queue, tasks[14]);
    clear_queue(&queue);
    printf("[Queue] Cleared. Current size: %d\n", get_queue_size(&queue));
    return 0;
}
