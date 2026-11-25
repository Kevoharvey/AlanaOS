#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>

#include "../../include/process_execution.h"

#define NUM_TASKS 3

int main(void) {

    // Each task contains a program, its arguments, and a final NULL.
    char *tasks[NUM_TASKS][4] = {
        {"echo", "Task is executing successfully!", NULL},
        {"sh", "-c", "exit 1", NULL},
        {"sh", "-c", "kill -TERM $$", NULL}
    };

    pid_t pids[NUM_TASKS];
    int completed[NUM_TASKS] = {0};
    int started = 0;
    int finished = 0;
    int successful = 0;
    int failed = 0;
    int terminated = 0;
    int errors = 0;

    // Keep log messages visible even when output is redirected.
    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("========================================\n");
    printf("          Alana\n");
    printf("========================================\n");
    printf("\n[PARENT] Monitor PID: %ld | Parent PID (shell): %ld\n",
           (long) getpid(), (long) getppid());

    // STEP 1: CREATE CHILD PROCESSES
    printf("\n[INFO] Creating child processes...\n\n");

    for (int i = 0; i < NUM_TASKS; i++) {
        pid_t pid = execute_task(i + 1, tasks[i]);

        if (pid < 0) {
            errors++;
            break;
        }

        pids[i] = pid;
        started++;
    }

    // STEP 2: MONITOR CHILD PROCESSES
    // Even if a fork failed, collect every child already started.
    int remaining = started;

    printf("\n[MONITOR] Parent %ld is monitoring %d child process(es)...\n\n",
           (long) getpid(), started);

    while (remaining > 0) {
        for (int i = 0; i < started; i++) {
            if (completed[i] != 0) {
                continue;
            }

            int status;
            pid_t result = waitpid(pids[i], &status, WNOHANG);

            if (result > 0) {
                completed[i] = 1;
                remaining--;
                finished++;

                if (WIFEXITED(status)) {
                    int exit_code = WEXITSTATUS(status);

                    if (exit_code == 0) {
                        successful++;
                        printf("[COMPLETED] PID: %ld | Exit Code: %d\n",
                               (long) result, exit_code);
                    }
                    else {
                        failed++;
                        printf("[FAILED] PID: %ld | Exit Code: %d\n",
                               (long) result, exit_code);
                    }
                }
                else if (WIFSIGNALED(status)) {
                    terminated++;
                    printf("[TERMINATED] PID: %ld | Signal: %d\n",
                           (long) result, WTERMSIG(status));
                }
            }
            else if (result == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("[ERROR] waitpid failed");
                completed[i] = 1;
                remaining--;
                errors++;
            }
        }

        if (remaining > 0) {
            struct timespec delay = {0, 200000000};
            nanosleep(&delay, NULL);
        }
    }

    // STEP 3: FINAL REPORT
    printf("\n========================================\n");
    printf("             FINAL REPORT\n");
    printf("========================================\n");
    printf("Parent PID        : %ld\n", (long) getpid());
    printf("Total Tasks       : %d\n", NUM_TASKS);
    printf("Started Tasks     : %d\n", started);
    printf("Finished Tasks    : %d\n", finished);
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
