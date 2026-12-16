#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>

#define NUM_WORKERS 4
#define NUM_TASKS 10

/*
 * Shared task queue.
 * All fields that can be changed by multiple threads are protected
 * by queue_mutex.
 */
typedef struct {
    int tasks[NUM_TASKS];
    int next_task;
    int completed_tasks;
    pthread_mutex_t queue_mutex;
} SharedQueue;

SharedQueue queue = {
    .tasks = {101, 102, 103, 104, 105, 106, 107, 108, 109, 110},
    .next_task = 0,
    .completed_tasks = 0,
    .queue_mutex = PTHREAD_MUTEX_INITIALIZER
};

void *worker(void *arg)
{
    int worker_id = *(int *)arg;

    while (1) {
        int task_id;

        /*
         * CRITICAL SECTION:
         * Lock before checking/updating the shared queue.
         * This prevents two workers from taking the same task.
         */
        pthread_mutex_lock(&queue.queue_mutex);

        if (queue.next_task >= NUM_TASKS) {
            pthread_mutex_unlock(&queue.queue_mutex);
            break;
        }

        task_id = queue.tasks[queue.next_task];
        queue.next_task++;

        printf("[Worker %d] Picked task %d\n", worker_id, task_id);

        pthread_mutex_unlock(&queue.queue_mutex);

        /*
         * Simulate task execution OUTSIDE the critical section.
         * Other workers can access the queue while this worker works.
         */
        usleep(200000);

        /*
         * Protect the shared completed_tasks counter too.
         */
        pthread_mutex_lock(&queue.queue_mutex);
        queue.completed_tasks++;
        printf("[Worker %d] Completed task %d (total completed: %d)\n",
               worker_id, task_id, queue.completed_tasks);
        pthread_mutex_unlock(&queue.queue_mutex);
    }

    printf("[Worker %d] No more tasks. Exiting.\n", worker_id);
    return NULL;
}

int main(void)
{
    pthread_t workers[NUM_WORKERS];
    int worker_ids[NUM_WORKERS];

    printf("=====================================\n");
    printf(" MINI OS - WORKER SYNCHRONIZATION DEMO\n");
    printf("=====================================\n");
    printf("Tasks: %d | Worker threads: %d\n\n", NUM_TASKS, NUM_WORKERS);

    for (int i = 0; i < NUM_WORKERS; i++) {
        worker_ids[i] = i + 1;

        int rc = pthread_create(&workers[i], NULL, worker, &worker_ids[i]);
        if (rc != 0) {
            fprintf(stderr, "pthread_create failed for worker %d (error %d)\n",
                    worker_ids[i], rc);
            exit(EXIT_FAILURE);
        }
    }

    /* Wait until every worker thread has finished. */
    for (int i = 0; i < NUM_WORKERS; i++) {
        int rc = pthread_join(workers[i], NULL);
        if (rc != 0) {
            fprintf(stderr, "pthread_join failed for worker %d (error %d)\n",
                    i + 1, rc);
            exit(EXIT_FAILURE);
        }
    }

    printf("\n=====================================\n");
    printf("FINAL SUMMARY\n");
    printf("Tasks completed: %d / %d\n",
           queue.completed_tasks, NUM_TASKS);
    printf("=====================================\n");

    pthread_mutex_destroy(&queue.queue_mutex);

    return (queue.completed_tasks == NUM_TASKS)
           ? EXIT_SUCCESS : EXIT_FAILURE;
}
