#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static int wait_for_child(pid_t child_pid, int *status)
{
    pid_t result;

    do {
        result = waitpid(child_pid, status, 0);
    } while (result < 0 && errno == EINTR);

    if (result < 0) {
        perror("[ERROR] waitpid failed");
        return -1;
    }

    return 0;
}

int main(int argc, char *argv[])
{
    int demonstrate_exec_failure = 0;

    if (argc == 2 && strcmp(argv[1], "--missing") == 0) {
        demonstrate_exec_failure = 1;
    } else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--missing]\n", argv[0]);
        return EXIT_FAILURE;
    }

    (void)setvbuf(stdout, NULL, _IOLBF, 0);
    printf("[MAIN] Process execution demo started | Parent PID: %ld\n",
           (long)getpid());

    fflush(NULL);
    pid_t fork_result = fork();
    if (fork_result < 0) {
        perror("[ERROR] fork failed");
        return EXIT_FAILURE;
    }

    if (fork_result == 0) {
        pid_t child_pid = getpid();
        pid_t parent_pid = getppid();

        printf("[CHILD] Before execvp() | PID: %ld | Parent PID: %ld\n",
               (long)child_pid, (long)parent_pid);

        if (demonstrate_exec_failure) {
            char *const args[] = {"alana_command_that_does_not_exist", NULL};
            printf("[CHILD] Trying a command that is not installed to show exec failure.\n");
            fflush(stdout);
            execvp(args[0], args);
        } else {
            char pid_text[32];
            (void)snprintf(pid_text, sizeof(pid_text), "%ld", (long)child_pid);

            /* ps reports this process's PID after exec replaces its image. */
            char *const args[] = {
                "ps", "-o", "pid,ppid,comm", "-p", pid_text, NULL
            };
            printf("[CHILD] Calling execvp(\"ps\", args) with arguments: ");
            for (size_t index = 1; args[index] != NULL; ++index) {
                printf("%s%s", index == 1 ? "" : " ", args[index]);
            }
            putchar('\n');
            fflush(stdout);
            execvp(args[0], args);
        }

        /* execvp() returns only when it could not start the requested program. */
        perror("[ERROR] execvp failed");
        _exit(127);
    }

    printf("[PARENT] fork() return value (child PID): %ld\n",
           (long)fork_result);
    printf("[PARENT] Waiting for child PID %ld to finish.\n",
           (long)fork_result);

    int status;
    if (wait_for_child(fork_result, &status) < 0) {
        return EXIT_FAILURE;
    }

    if (WIFEXITED(status)) {
        int exit_code = WEXITSTATUS(status);
        printf("[PARENT] Child PID %ld exited normally with status %d.\n",
               (long)fork_result, exit_code);
        return exit_code == EXIT_SUCCESS ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (WIFSIGNALED(status)) {
        printf("[PARENT] Child PID %ld was terminated by signal %d.\n",
               (long)fork_result, WTERMSIG(status));
        return EXIT_FAILURE;
    }

    fprintf(stderr, "[ERROR] Child PID %ld ended in an unexpected state.\n",
            (long)fork_result);
    return EXIT_FAILURE;
}
