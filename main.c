#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <errno.h>
#include <time.h>

#include "process_execution.h"

#define NUM_TASKS 3

typedef enum {
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED,
    TASK_TERMINATED,
    TASK_WAIT_ERROR
} TaskStatus;

typedef struct {
    pid_t pid;
    TaskStatus status;
} TaskProcess;

int main(void) {
    char *tasks[NUM_TASKS][4] = {
        {"echo", "Task is executing successfully!", NULL},
        {"sh", "-c", "exit 1", NULL},
        {"sh", "-c", "kill -TERM $$", NULL}
    };

    TaskProcess processes[NUM_TASKS];
    int started = 0;
    int errors = 0;

    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("========================================\n");
    printf("          MINI OS TASK MANAGER\n");
    printf("========================================\n");

    printf("\n[INFO] Creating child processes...\n\n");

    for (int i = 0; i < NUM_TASKS; i++) {
        pid_t pid = execute_task(i + 1, tasks[i]);

        if (pid < 0) {
            errors++;
            break;
        }

        processes[i] = (TaskProcess){pid, TASK_RUNNING};
        started++;
    }

    int remaining = started;

    printf("\n[MONITOR] Parent is monitoring all processes...\n\n");

    while (remaining > 0) {
        for (int i = 0; i < started; i++) {
            TaskProcess *process = &processes[i];
            if (process->status != TASK_RUNNING) {
                continue;
            }

            int status;
            pid_t result = waitpid(process->pid, &status, WNOHANG);

            if (result == 0) {
                continue;
            }

            if (result == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("[ERROR] waitpid failed");
                process->status = TASK_WAIT_ERROR;
            } else if (WIFEXITED(status)) {
                int exit_code = WEXITSTATUS(status);

                if (exit_code == 0) {
                    process->status = TASK_COMPLETED;
                    printf("[COMPLETED] PID: %ld | Exit Code: %d\n",
                           (long) process->pid, exit_code);
                } else {
                    process->status = TASK_FAILED;
                    printf("[FAILED] PID: %ld | Exit Code: %d\n",
                           (long) process->pid, exit_code);
                }
            } else if (WIFSIGNALED(status)) {
                process->status = TASK_TERMINATED;
                printf("[TERMINATED] PID: %ld | Signal: %d\n",
                       (long) process->pid, WTERMSIG(status));
            } else {
                continue;
            }

            remaining--;
        }

        if (remaining > 0) {
            struct timespec delay = {0, 200000000};
            nanosleep(&delay, NULL);
        }
    }

    int successful = 0;
    int failed = 0;
    int terminated = 0;

    for (int i = 0; i < started; i++) {
        switch (processes[i].status) {
        case TASK_COMPLETED:
            successful++;
            break;
        case TASK_FAILED:
            failed++;
            break;
        case TASK_TERMINATED:
            terminated++;
            break;
        case TASK_WAIT_ERROR:
            errors++;
            break;
        case TASK_RUNNING:
            break;
        }
    }

    printf("\n========================================\n");
    printf("             FINAL REPORT\n");
    printf("========================================\n");
    printf("Total Tasks       : %d\n", NUM_TASKS);
    printf("Started Tasks     : %d\n", started);
    printf("Finished Tasks    : %d\n", successful + failed + terminated);
    printf("Successful Tasks  : %d\n", successful);
    printf("Failed Tasks      : %d\n", failed);
    printf("Terminated Tasks  : %d\n", terminated);

    if (errors == 0) {
        printf("Monitoring Status : Completed\n");
        printf("\n[MONITOR] All child processes have been collected.\n");
    }
    else {
        printf("Monitoring Status : Errors occurred\n");
        printf("\n[MONITOR] Some tasks could not be started or monitored.\n");
    }

    printf("========================================\n");

    if (errors > 0 || failed > 0 || terminated > 0) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
