#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#define TASK_COUNT 2

typedef struct {
    pid_t pid;
    const char *status;
} Task;

int main(void)
{
    Task tasks[TASK_COUNT];
    int exit_codes[TASK_COUNT] = {EXIT_SUCCESS, EXIT_FAILURE};
    int started = 0;
    int monitor_result = EXIT_SUCCESS;

    for (int i = 0; i < TASK_COUNT; i++) {
        pid_t pid = fork();

        if (pid == -1) {
            perror("fork");
            monitor_result = EXIT_FAILURE;
            break;
        }
        if (pid == 0) {
            _exit(exit_codes[i]);
        }

        tasks[i] = (Task){pid, "Running"};
        started++;
        printf("Task %d | PID %ld | %s\n", i + 1, (long)pid, tasks[i].status);
    }

    puts("\nFinal task statuses");

    for (int i = 0; i < started; i++) {
        int status;
        pid_t result;

        do {
            result = waitpid(tasks[i].pid, &status, 0);
        } while ((result == -1 && errno == EINTR) ||
                 (result > 0 && !WIFEXITED(status) && !WIFSIGNALED(status)));

        if (result == -1) {
            perror("waitpid");
            tasks[i].status = "Wait error";
            monitor_result = EXIT_FAILURE;
        } else if (WIFSIGNALED(status)) {
            tasks[i].status = "Terminated by signal";
        } else if (WEXITSTATUS(status) == EXIT_SUCCESS) {
            tasks[i].status = "Completed";
        } else {
            tasks[i].status = "Failed";
        }

        printf("Task %d | PID %ld | %s\n",
               i + 1, (long)tasks[i].pid, tasks[i].status);
    }

    return monitor_result;
}
