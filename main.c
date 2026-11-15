#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>

#define NUM_TASKS 3

int main() {

    pid_t pids[NUM_TASKS];

    int completed[NUM_TASKS] = {0};
    int status;

    int remaining = NUM_TASKS;

    printf("========================================\n");
    printf("          MINI OS TASK MANAGER\n");
    printf("========================================\n");

    // =====================================
    // STEP 1: CREATE CHILD PROCESSES
    // =====================================

    printf("\n[INFO] Creating child processes...\n\n");

    for (int i = 0; i < NUM_TASKS; i++) {

        pid_t pid = fork();

        if (pid < 0) {

            perror("[ERROR] Fork failed");
            exit(EXIT_FAILURE);
        }

        if (pid == 0) {

            // Child Process

            printf("[STARTED] Task %d | PID: %d\n",
                   i + 1, getpid());

            fflush(stdout);

            sleep((i + 1) * 2);

            // TEST 1: NORMAL COMPLETION
            if (i == 0) {

                printf("[FINISHED] Task %d completed successfully.\n",
                       i + 1);

                exit(0);
            }

            // TEST 2: FAILED EXECUTION
            else if (i == 1) {

                printf("[ERROR] Task %d failed during execution.\n",
                       i + 1);

                fflush(stdout);

                exit(1);
            }

            // TEST 3: ABNORMAL TERMINATION
            else if (i == 2) {

                printf("[ERROR] Task %d terminated by signal.\n",
                       i + 1);

                fflush(stdout);

                raise(SIGTERM);
            }

            exit(EXIT_SUCCESS);
        }

        // Parent stores Child PID
        pids[i] = pid;
    }

    // =====================================
    // STEP 2: MONITOR CHILD PROCESSES
    // =====================================

    printf("\n[MONITOR] Parent is monitoring all processes...\n\n");

    while (remaining > 0) {

        for (int i = 0; i < NUM_TASKS; i++) {

            if (completed[i] == 0) {

                pid_t result = waitpid(
                    pids[i],
                    &status,
                    WNOHANG
                );

                // Child Process has finished
                if (result > 0) {

                    completed[i] = 1;
                    remaining--;

                    // Check normal termination
                    if (WIFEXITED(status)) {

                        int exit_code = WEXITSTATUS(status);

                        if (exit_code == 0) {

                            printf("[COMPLETED] PID: %d | Exit Code: %d\n",
                                   result, exit_code);
                        }

                        else {

                            printf("[FAILED] PID: %d | Exit Code: %d\n",
                                   result, exit_code);
                        }
                    }

                    // Check signal termination
                    else if (WIFSIGNALED(status)) {

                        printf("[TERMINATED] PID: %d | Signal: %d\n",
                               result, WTERMSIG(status));
                    }

                }

                // Error handling
                else if (result == -1) {

                    if (errno == EINTR) {
                        continue;
                    }

                    perror("[ERROR] waitpid failed");

                    completed[i] = 1;
                    remaining--;
                }

                // result == 0 means process is still running
            }
        }

        // Small delay before checking again
        usleep(200000);
    }

    // =====================================
    // STEP 3: FINAL REPORT
    // =====================================

    printf("\n========================================\n");
    printf("             FINAL REPORT\n");
    printf("========================================\n");

    printf("Total Tasks       : %d\n", NUM_TASKS);
    printf("Finished Tasks    : %d\n", NUM_TASKS - remaining);
    printf("Monitoring Status : Completed\n");

    printf("\n[MONITOR] All child processes have been collected.\n");

    printf("========================================\n");

    return 0;
}
