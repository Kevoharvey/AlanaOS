#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WORKER_COUNT 4

typedef enum {
    TASK_SUM,
    TASK_FACTORIAL,
    TASK_AVERAGE,
    TASK_MAXIMUM
} TaskType;

typedef struct {
    int worker_id;
    TaskType task_type;
    const char *description;
    const int *values;
    size_t value_count;
    int input;
    pthread_t thread_id;
    long long integer_result;
    double decimal_result;
    int completed;
} WorkerData;

static const int average_values[] = {10, 20, 30, 40, 50, 60};
static const int maximum_values[] = {12, 88, 34, 56, 91, 27};

static void *run_worker(void *argument)
{
    WorkerData *worker = argument;
    worker->thread_id = pthread_self();

    /* pthread_t is opaque, so display a worker label and compare with pthread_equal(). */
   printf("[Worker %d] Started | Task: %s\n",
       worker->worker_id, worker->description);

    switch (worker->task_type) {
    case TASK_SUM:
        worker->integer_result = 0;
        for (int value = 1; value <= 100; ++value) {
            worker->integer_result += value;
        }
        break;
    case TASK_FACTORIAL:
        worker->integer_result = 1;
        for (int value = 2; value <= worker->input; ++value) {
            worker->integer_result *= value;
        }
        break;
    case TASK_AVERAGE: {
        long long total = 0;
        for (size_t index = 0; index < worker->value_count; ++index) {
            total += worker->values[index];
        }
        worker->decimal_result = (double)total / (double)worker->value_count;
        break;
    }
    case TASK_MAXIMUM:
        worker->integer_result = worker->values[0];
        for (size_t index = 1; index < worker->value_count; ++index) {
            if (worker->values[index] > worker->integer_result) {
                worker->integer_result = worker->values[index];
            }
        }
        break;
    }

    worker->completed = 1;
    if (worker->task_type == TASK_AVERAGE) {
        printf("[Worker %d] Result: %.2f | Status: COMPLETED\n",
               worker->worker_id, worker->decimal_result);
    } else {
        printf("[Worker %d] Result: %lld | Status: COMPLETED\n",
               worker->worker_id, worker->integer_result);
    }

    pthread_exit(NULL);
}

static int result_is_correct(int index, const WorkerData *worker)
{
    if (!worker->completed) {
        return 0;
    }

    switch (index) {
    case 0:
        return worker->integer_result == 5050;
    case 1:
        return worker->integer_result == 720;
    case 2:
        return worker->decimal_result == 35.0;
    case 3:
        return worker->integer_result == 91;
    default:
        return 0;
    }
}

int main(void)
{
    WorkerData workers[WORKER_COUNT] = {
        {
            .worker_id = 1,
            .task_type = TASK_SUM,
            .description = "sum numbers from 1 to 100"
        },
        {
            .worker_id = 2,
            .task_type = TASK_FACTORIAL,
            .description = "calculate factorial of 6",
            .input = 6
        },
        {
            .worker_id = 3,
            .task_type = TASK_AVERAGE,
            .description = "average of {10, 20, 30, 40, 50, 60}",
            .values = average_values,
            .value_count = sizeof(average_values) / sizeof(average_values[0])
        },
        {
            .worker_id = 4,
            .task_type = TASK_MAXIMUM,
            .description = "maximum of {12, 88, 34, 56, 91, 27}",
            .values = maximum_values,
            .value_count = sizeof(maximum_values) / sizeof(maximum_values[0])
        }
    };
    pthread_t threads[WORKER_COUNT];
    int created[WORKER_COUNT] = {0};
    int failed = 0;

    puts("=== AlanaOS Worker Thread Demo ===");

    /* Create every worker before joining any of them. */
    for (int index = 0; index < WORKER_COUNT; ++index) {
        int error = pthread_create(&threads[index], NULL, run_worker,
                                   &workers[index]);
        if (error != 0) {
            fprintf(stderr, "pthread_create for Worker %d: %s\n",
                    index + 1, strerror(error));
            failed = 1;
            continue;
        }
        created[index] = 1;
    }

    for (int index = 0; index < WORKER_COUNT; ++index) {
        if (!created[index]) {
            continue;
        }

        int error = pthread_join(threads[index], NULL);
        if (error != 0) {
            fprintf(stderr, "pthread_join for Worker %d: %s\n",
                    index + 1, strerror(error));
            failed = 1;
            continue;
        }

        if (!pthread_equal(threads[index], workers[index].thread_id)) {
            fprintf(stderr, "Worker %d thread ID did not match.\n",
                    index + 1);
            failed = 1;
        }
        if (!result_is_correct(index, &workers[index])) {
            fprintf(stderr, "Worker %d result was incorrect.\n",
                    index + 1);
            failed = 1;
        }
    }

    if (!failed) {
        puts("[Main] All four workers joined and returned the expected results.");
    }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
