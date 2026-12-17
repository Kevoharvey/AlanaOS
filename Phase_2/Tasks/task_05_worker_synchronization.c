#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WORKER_COUNT 4
#define QUEUE_CAPACITY 10

typedef struct {
    int task_id;
    int data;
} Task;

typedef struct {
    Task tasks[QUEUE_CAPACITY];
    int front;
    int rear;
    int count;
} TaskQueue;

typedef struct {
    int worker_id;
    int failed;
} WorkerArgs;

static TaskQueue task_queue;
static pthread_mutex_t queue_mutex;
static pthread_cond_t queue_condition;
static int shutdown_workers = 0;
static int completed_tasks = 0;

static void report_pthread_error(const char *operation, int error)
{
    fprintf(stderr, "%s: %s\n", operation, strerror(error));
}

static int enqueue(TaskQueue *queue, Task task)
{
    if (queue->count == QUEUE_CAPACITY) {
        return 0;
    }

    queue->tasks[queue->rear] = task;
    queue->rear = (queue->rear + 1) % QUEUE_CAPACITY;
    ++queue->count;
    return 1;
}

static int dequeue(TaskQueue *queue, Task *task)
{
    if (queue->count == 0) {
        return 0;
    }

    *task = queue->tasks[queue->front];
    queue->front = (queue->front + 1) % QUEUE_CAPACITY;
    --queue->count;
    return 1;
}

static void *worker_thread(void *argument)
{
    WorkerArgs *worker = argument;

    for (;;) {
        int error = pthread_mutex_lock(&queue_mutex);
        if (error != 0) {
            report_pthread_error("pthread_mutex_lock", error);
            worker->failed = 1;
            return NULL;
        }

        while (task_queue.count == 0 && !shutdown_workers) {
            error = pthread_cond_wait(&queue_condition, &queue_mutex);
            if (error != 0) {
                report_pthread_error("pthread_cond_wait", error);
                worker->failed = 1;
                pthread_mutex_unlock(&queue_mutex);
                return NULL;
            }
        }

        if (task_queue.count == 0 && shutdown_workers) {
            error = pthread_mutex_unlock(&queue_mutex);
            if (error != 0) {
                report_pthread_error("pthread_mutex_unlock", error);
                worker->failed = 1;
            }
            printf("[Worker %d] Queue empty; exiting.\n", worker->worker_id);
            return NULL;
        }

        Task task;
        if (!dequeue(&task_queue, &task)) {
            fprintf(stderr, "[Worker %d] Could not remove a task.\n",
                    worker->worker_id);
            worker->failed = 1;
            pthread_mutex_unlock(&queue_mutex);
            return NULL;
        }

        error = pthread_mutex_unlock(&queue_mutex);
        if (error != 0) {
            report_pthread_error("pthread_mutex_unlock", error);
            worker->failed = 1;
            return NULL;
        }

        printf("[Worker %d] Processing task %d (data: %d).\n",
               worker->worker_id, task.task_id, task.data);
        int result = task.data * task.data;
        printf("[Worker %d] Task %d result: %d.\n",
               worker->worker_id, task.task_id, result);

        error = pthread_mutex_lock(&queue_mutex);
        if (error != 0) {
            report_pthread_error("pthread_mutex_lock", error);
            worker->failed = 1;
            return NULL;
        }
        ++completed_tasks;
        error = pthread_mutex_unlock(&queue_mutex);
        if (error != 0) {
            report_pthread_error("pthread_mutex_unlock", error);
            worker->failed = 1;
            return NULL;
        }
    }
}

int main(void)
{
    (void)setvbuf(stdout, NULL, _IOLBF, 0);

    pthread_t threads[WORKER_COUNT];
    WorkerArgs workers[WORKER_COUNT];
    int created[WORKER_COUNT] = {0};
    int created_count = 0;
    int failed = 0;

    int error = pthread_mutex_init(&queue_mutex, NULL);
    if (error != 0) {
        report_pthread_error("pthread_mutex_init", error);
        return EXIT_FAILURE;
    }

    error = pthread_cond_init(&queue_condition, NULL);
    if (error != 0) {
        report_pthread_error("pthread_cond_init", error);
        pthread_mutex_destroy(&queue_mutex);
        return EXIT_FAILURE;
    }

    task_queue.front = 0;
    task_queue.rear = 0;
    task_queue.count = 0;

    puts("=== AlanaOS Producer-Consumer Queue ===");
    for (int index = 0; index < WORKER_COUNT; ++index) {
        workers[index].worker_id = index + 1;
        workers[index].failed = 0;

        error = pthread_create(&threads[index], NULL, worker_thread,
                               &workers[index]);
        if (error != 0) {
            report_pthread_error("pthread_create", error);
            failed = 1;
            continue;
        }
        created[index] = 1;
        ++created_count;
    }

    for (int task_id = 1; task_id <= QUEUE_CAPACITY; ++task_id) {
        error = pthread_mutex_lock(&queue_mutex);
        if (error != 0) {
            report_pthread_error("pthread_mutex_lock in producer", error);
            failed = 1;
            break;
        }

        Task task = {task_id, task_id};
        if (enqueue(&task_queue, task)) {
            printf("[Main] Added task %d.\n", task_id);
            error = pthread_cond_signal(&queue_condition);
            if (error != 0) {
                report_pthread_error("pthread_cond_signal", error);
                failed = 1;
            }
        } else {
            fprintf(stderr, "[Main] Queue full; task %d was not added.\n",
                    task_id);
            failed = 1;
        }

        error = pthread_mutex_unlock(&queue_mutex);
        if (error != 0) {
            report_pthread_error("pthread_mutex_unlock in producer", error);
            failed = 1;
            break;
        }
    }

    error = pthread_mutex_lock(&queue_mutex);
    if (error == 0) {
        shutdown_workers = 1;
        puts("[Main] All tasks added; broadcasting shutdown.");
        error = pthread_cond_broadcast(&queue_condition);
        if (error != 0) {
            report_pthread_error("pthread_cond_broadcast", error);
            failed = 1;
        }
        error = pthread_mutex_unlock(&queue_mutex);
        if (error != 0) {
            report_pthread_error("pthread_mutex_unlock after shutdown", error);
            failed = 1;
        }
    } else {
        report_pthread_error("pthread_mutex_lock before shutdown", error);
        failed = 1;
    }

    for (int index = 0; index < WORKER_COUNT; ++index) {
        if (!created[index]) {
            continue;
        }

        error = pthread_join(threads[index], NULL);
        if (error != 0) {
            report_pthread_error("pthread_join", error);
            failed = 1;
        } else if (workers[index].failed) {
            fprintf(stderr, "Worker %d did not finish successfully.\n",
                    workers[index].worker_id);
            failed = 1;
        }
    }

    error = pthread_mutex_lock(&queue_mutex);
    if (error == 0) {
        printf("[Main] Completed tasks: %d/%d.\n",
               completed_tasks, QUEUE_CAPACITY);
        if (completed_tasks != QUEUE_CAPACITY ||
            task_queue.count != 0) {
            failed = 1;
        }
        error = pthread_mutex_unlock(&queue_mutex);
        if (error != 0) {
            report_pthread_error("pthread_mutex_unlock for final results",
                                 error);
            failed = 1;
        }
    } else {
        report_pthread_error("pthread_mutex_lock for final results", error);
        failed = 1;
    }

    if (created_count != WORKER_COUNT) {
        failed = 1;
    }

    error = pthread_cond_destroy(&queue_condition);
    if (error != 0) {
        report_pthread_error("pthread_cond_destroy", error);
        failed = 1;
    }
    error = pthread_mutex_destroy(&queue_mutex);
    if (error != 0) {
        report_pthread_error("pthread_mutex_destroy", error);
        failed = 1;
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
