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

    // Keep the order of parent and child lines readable when redirected.
    setvbuf(stdout, NULL, _IOLBF, 0);

    printf("Monitor parent PID %ld\n\n", (long)getpid());

    for (int i = 0; i < TASK_COUNT; i++) {
        pid_t pid = fork();

        if (pid == -1) {
            perror("fork");
            monitor_result = EXIT_FAILURE;
            break;
        }
        if (pid == 0) {
            // The child identifies itself and the parent that created it.
            printf("Task %d | child PID %ld | parent PID %ld | exiting with code %d\n",
                   i + 1, (long)getpid(), (long)getppid(), exit_codes[i]);
            fflush(stdout);
            _exit(exit_codes[i]);
        }

        tasks[i] = (Task){pid, "Running"};
        started++;
        printf("Task %d | PID %ld | %s (created by parent %ld)\n",
               i + 1, (long)pid, tasks[i].status, (long)getpid());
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
            printf("Task %d | PID %ld | %s\n",
                   i + 1, (long)tasks[i].pid, tasks[i].status);
        } else if (WIFSIGNALED(status)) {
            tasks[i].status = "Terminated by signal";
            printf("Task %d | PID %ld | %s %d\n",
                   i + 1, (long)tasks[i].pid, tasks[i].status,
                   WTERMSIG(status));
        } else {
            int exit_code = WEXITSTATUS(status);
            tasks[i].status = exit_code == EXIT_SUCCESS ? "Completed" : "Failed";
            printf("Task %d | PID %ld | %s (exit code %d)\n",
                   i + 1, (long)tasks[i].pid, tasks[i].status, exit_code);
        }
    }

    return monitor_result;
}
