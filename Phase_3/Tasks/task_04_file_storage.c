/* Task 04: Store task information, execution logs, and results in files. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { TASK_COUNT = 10, TASK_NAME_LENGTH = 32 };

/* Relative to the project root, so run the program from there. */
static const char RECORDS_PATH[] = "data/phase3_task_records.txt";
static const char LOGS_PATH[] = "data/phase3_execution_logs.txt";
static const char RESULTS_PATH[] = "data/phase3_task_results.txt";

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

static const char *status_name(TaskStatus status)
{
    switch (status) {
        case TASK_PENDING: return "PENDING";
        case TASK_RUNNING: return "RUNNING";
        case TASK_COMPLETED: return "COMPLETED";
        case TASK_FAILED: return "FAILED";
        default: return "UNKNOWN";
    }
}

static int save_task(FILE *file, const Task *task)
{
    return fprintf(file, "Task %d | %s | Input: %d | Status: %s\n",
                   task->task_id, task->name, task->data,
                   status_name(task->status)) >= 0;
}

static int save_log(FILE *file, int id, const char *message)
{
    time_t now = time(NULL);
    struct tm *time_info = localtime(&now);
    char timestamp[32] = "Unknown time";

    if (time_info != NULL)
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S",
                 time_info);

    return fprintf(file, "[%s] Task %d: %s\n",
                   timestamp, id, message) >= 0;
}

static int save_result(FILE *file, const Task *task,
                       long long result, int exit_status)
{
    return fprintf(file, "Task %d | Result: %lld | Exit: %d | Status: %s\n",
                   task->task_id, result, exit_status,
                   status_name(task->status)) >= 0;
}

int main(void)
{
    FILE *records = fopen(RECORDS_PATH, "a");
    FILE *logs = fopen(LOGS_PATH, "a");
    FILE *results = fopen(RESULTS_PATH, "a");
    int completed = 0, failed = 0, success = 1;

    if (records == NULL || logs == NULL || results == NULL) {
        perror("Could not open storage files");
        success = 0;
        goto cleanup;
    }

    puts("=== AlanaOS File Storage ===");

    for (int id = 1; id <= TASK_COUNT; ++id) {
        Task task = {.task_id = id, .data = id * 10,
                     .status = TASK_PENDING};
        long long result = 0;
        int exit_status = 0;

        snprintf(task.name, sizeof(task.name), "Task_%d", id);

        if (!save_task(records, &task) ||
            !save_log(logs, id, "Task submitted.")) {
            perror("Error saving pending task");
            success = 0;
            break;
        }

        task.status = TASK_RUNNING;
        if (!save_task(records, &task) ||
            !save_log(logs, id, "Task started.")) {
            perror("Error saving running task");
            success = 0;
            break;
        }
      
        if (id == 5) {
            task.status = TASK_FAILED;
            exit_status = 1;
            ++failed;
        } else {
            task.status = TASK_COMPLETED;
            result = (long long)task.data * task.data;
            ++completed;
        }

        if (!save_task(records, &task) ||
            !save_result(results, &task, result, exit_status) ||
            !save_log(logs, id, status_name(task.status))) {
            perror("Error saving task result");
            success = 0;
            break;
        }

        printf("[Stored] Task %d | %s\n", id, status_name(task.status));
    }

    if (success &&
        (fprintf(records, "Completed: %d | Failed: %d\n",
                 completed, failed) < 0 ||
         fprintf(logs, "Completed: %d | Failed: %d\n",
                 completed, failed) < 0 ||
         fprintf(results, "Completed: %d | Failed: %d\n",
                 completed, failed) < 0)) {
        perror("Error writing summary");
        success = 0;
    }

cleanup:
    if (records != NULL && fclose(records) != 0) {
        perror(RECORDS_PATH);
        success = 0;
    }
    if (logs != NULL && fclose(logs) != 0) {
        perror(LOGS_PATH);
        success = 0;
    }
    if (results != NULL && fclose(results) != 0) {
        perror(RESULTS_PATH);
        success = 0;
    }

    if (success) {
        printf("\nCompleted: %d | Failed: %d\n", completed, failed);
        puts("Storage completed successfully.");
    }

    return success && completed + failed == TASK_COUNT
               ? EXIT_SUCCESS : EXIT_FAILURE;
}           
