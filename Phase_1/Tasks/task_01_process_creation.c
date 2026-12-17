#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

#define CHILD_COUNT 2

static void run_child(int child_number, unsigned int delay_seconds)
{
    printf("[CHILD] Child %d Started | PID: %ld | Parent PID: %ld\n",
           child_number, (long)getpid(), (long)getppid());
    printf("[CHILD] Child %d is beginning its independent task.\n",
           child_number);
    fflush(stdout);

    /* Retry the remaining delay if sleep() is interrupted by a signal. */
    unsigned int remaining = delay_seconds;
    while (remaining > 0) {
        remaining = sleep(remaining);
    }

    if (child_number == 1) {
        int sum = 0;
        for (int value = 1; value <= 10; ++value) {
            sum += value;
        }
        printf("[CHILD] Child 1 calculated the sum from 1 to 10: %d\n", sum);
    } else {
        unsigned long long factorial = 1;
        for (unsigned int value = 2; value <= 6; ++value) {
            factorial *= value;
        }
        printf("[CHILD] Child 2 calculated 6!: %llu\n", factorial);
    }

    printf("[CHILD] Child %d Finished | PID: %ld\n",
           child_number, (long)getpid());
    fflush(stdout);
    exit(EXIT_SUCCESS);
}

int main(void)
{
    pid_t child_pids[CHILD_COUNT] = {0};
    int fork_failed = 0;
    unsigned int longest_delay = 0;

    /* Keep messages readable both in a terminal and when output is captured. */
    (void)setvbuf(stdout, NULL, _IOLBF, 0);

    printf("[MAIN] Parent Process Started | PID: %ld\n", (long)getpid());

    for (int index = 0; index < CHILD_COUNT; ++index) {
        int child_number = index + 1;
        unsigned int delay_seconds = (unsigned int)child_number;

        printf("[PROCESS] Creating Child %d\n", child_number);
        fflush(stdout);

        pid_t fork_result = fork();
        if (fork_result < 0) {
            perror("[ERROR] fork failed");
            fork_failed = 1;
            continue;
        }

        if (fork_result == 0) {
            run_child(child_number, delay_seconds);
        }

        /* In the parent, fork() returns the new child's PID. */
        child_pids[index] = fork_result;
        if (delay_seconds > longest_delay) {
            longest_delay = delay_seconds;
        }
        printf("[PARENT] fork() return value for Child %d: %ld\n",
               child_number, (long)fork_result);
    }

    printf("[PARENT] Child PID report (parent PID: %ld)\n", (long)getpid());
    for (int index = 0; index < CHILD_COUNT; ++index) {
        if (child_pids[index] > 0) {
            printf("[PARENT] Child %d PID: %ld\n",
                   index + 1, (long)child_pids[index]);
        } else {
            printf("[PARENT] Child %d was not created.\n", index + 1);
        }
    }

    if (longest_delay > 0) {
        unsigned int parent_delay = longest_delay + 1;
        printf("[PARENT] Keeping the demonstration open for %u seconds.\n",
               parent_delay);
        unsigned int remaining = parent_delay;
        while (remaining > 0) {
            remaining = sleep(remaining);
        }
    }

    printf("[MAIN] Parent Process Finished | PID: %ld\n", (long)getpid());
    return fork_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
