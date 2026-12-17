#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHILD_COUNT 4
#define EXPECTED_FAILURE_STATUS 7

typedef enum {
    EXPECT_SUCCESS,
    EXPECT_FAILURE,
    EXPECT_SIGNAL,
    EXPECT_LONG_TASK
} ExpectedOutcome;

typedef struct {
    int task_id;
    const char *name;
    unsigned int delay_seconds;
    ExpectedOutcome expected_outcome;
    pid_t pid;
    int collected;
    int wait_status;
} ChildTask;

static ChildTask tasks[CHILD_COUNT] = {
    {1, "success", 1, EXPECT_SUCCESS, -1, 0, 0},
    {2, "nonzero exit", 2, EXPECT_FAILURE, -1, 0, 0},
    {3, "signal termination", 3, EXPECT_SIGNAL, -1, 0, 0},
    {4, "long-running task", 5, EXPECT_LONG_TASK, -1, 0, 0}
};

static void pause_for(unsigned int seconds)
{
    unsigned int remaining = seconds;
    while (remaining > 0) {
        remaining = sleep(remaining);
    }
}

static void run_child(const ChildTask *task)
{
    printf("[CHILD] Task %d (%s) started | PID: %ld | Parent PID: %ld\n",
           task->task_id, task->name, (long)getpid(), (long)getppid());
    fflush(stdout);

    pause_for(task->delay_seconds);

    switch (task->expected_outcome) {
    case EXPECT_SUCCESS:
        puts("[CHILD] Successful task is finishing with status 0.");
        fflush(stdout);
        _exit(EXIT_SUCCESS);

    case EXPECT_FAILURE:
        printf("[CHILD] Failure scenario is finishing with status %d.\n",
               EXPECTED_FAILURE_STATUS);
        fflush(stdout);
        _exit(EXPECTED_FAILURE_STATUS);

    case EXPECT_SIGNAL:
        printf("[CHILD] Signal scenario is sending SIGTERM to PID %ld.\n",
               (long)getpid());
        fflush(stdout);
        if (kill(getpid(), SIGTERM) == -1) {
            perror("[CHILD] kill failed");
            _exit(EXIT_FAILURE);
        }
        _exit(EXIT_FAILURE);

    case EXPECT_LONG_TASK:
        puts("[CHILD] Long-running task finished with status 0.");
        fflush(stdout);
        _exit(EXIT_SUCCESS);
    }

    _exit(EXIT_FAILURE);
}

static int report_outcome(const ChildTask *task, int status)
{
    if (WIFEXITED(status)) {
        int exit_code = WEXITSTATUS(status);
        printf("[PARENT] Task %d (%s), PID %ld exited normally with status %d.\n",
               task->task_id, task->name, (long)task->pid, exit_code);

        if (task->expected_outcome == EXPECT_FAILURE) {
            return exit_code == EXPECTED_FAILURE_STATUS;
        }
        return (task->expected_outcome == EXPECT_SUCCESS ||
                task->expected_outcome == EXPECT_LONG_TASK) &&
               exit_code == EXIT_SUCCESS;
    }

    if (WIFSIGNALED(status)) {
        int signal_number = WTERMSIG(status);
        printf("[PARENT] Task %d (%s), PID %ld was terminated by signal %d.\n",
               task->task_id, task->name, (long)task->pid, signal_number);
        return task->expected_outcome == EXPECT_SIGNAL &&
               signal_number == SIGTERM;
    }

    printf("[PARENT] Task %d (%s), PID %ld ended in an unrecognized state.\n",
           task->task_id, task->name, (long)task->pid);
    return 0;
}

static int collect_child(ChildTask *task)
{
    int status;
    pid_t result;

    printf("[PARENT] Blocking waitpid() for Task %d, PID %ld.\n",
           task->task_id, (long)task->pid);
    do {
        result = waitpid(task->pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1) {
        perror("[PARENT] waitpid failed");
        return 0;
    }

    task->collected = 1;
    task->wait_status = status;
    return report_outcome(task, status);
}

int main(void)
{
    int creation_failed = 0;
    int created_count = 0;
    int outcome_checks_passed = 0;
    int nonblocking_check_passed = 0;

    (void)setvbuf(stdout, NULL, _IOLBF, 0);
    printf("[MAIN] Process synchronization demo started | PID: %ld\n",
           (long)getpid());

    for (int index = 0; index < CHILD_COUNT; ++index) {
        printf("[PARENT] Creating Task %d (%s).\n",
               tasks[index].task_id, tasks[index].name);
        fflush(NULL);

        pid_t fork_result = fork();
        if (fork_result == -1) {
            perror("[PARENT] fork failed");
            creation_failed = 1;
            continue;
        }

        if (fork_result == 0) {
            run_child(&tasks[index]);
        }

        tasks[index].pid = fork_result;
        ++created_count;
        printf("[PARENT] fork() returned PID %ld for Task %d.\n",
               (long)fork_result, tasks[index].task_id);
    }

    ChildTask *long_task = &tasks[CHILD_COUNT - 1];
    if (long_task->pid > 0) {
        int status;
        pid_t result;
        do {
            result = waitpid(long_task->pid, &status, WNOHANG);
        } while (result == -1 && errno == EINTR);

        if (result == 0) {
            nonblocking_check_passed = 1;
            printf("[PARENT] WNOHANG check: Task %d (PID %ld) is still running; parent did not block.\n",
                   long_task->task_id, (long)long_task->pid);
        } else if (result == long_task->pid) {
            long_task->collected = 1;
            long_task->wait_status = status;
            printf("[PARENT] WNOHANG check: Task %d finished before the non-blocking check.\n",
                   long_task->task_id);
        } else {
            perror("[PARENT] non-blocking waitpid failed");
            creation_failed = 1;
        }
    }

    /* Collect children one by one, retrying interrupted blocking waits. */
    for (int index = 0; index < CHILD_COUNT; ++index) {
        ChildTask *task = &tasks[index];
        if (task->pid <= 0) {
            continue;
        }

        int outcome_matches;
        if (task->collected) {
            outcome_matches = report_outcome(task, task->wait_status);
        } else {
            outcome_matches = collect_child(task);
        }

        if (outcome_matches) {
            ++outcome_checks_passed;
        } else {
            creation_failed = 1;
        }
    }

    int all_children_collected = 1;
    for (int index = 0; index < CHILD_COUNT; ++index) {
        if (tasks[index].pid > 0 && !tasks[index].collected) {
            all_children_collected = 0;
        }
    }

    int all_checks_passed = !creation_failed &&
                            created_count == CHILD_COUNT &&
                            outcome_checks_passed == CHILD_COUNT &&
                            nonblocking_check_passed &&
                            all_children_collected;

    printf("[REPORT] Children created: %d/%d\n", created_count, CHILD_COUNT);
    printf("[REPORT] Expected exit/signal outcomes: %d/%d\n",
           outcome_checks_passed, created_count);
    printf("[REPORT] Non-blocking running check: %s\n",
           nonblocking_check_passed ? "PASSED" : "FAILED");
    printf("[REPORT] All created children collected: %s\n",
           all_children_collected ? "YES" : "NO");
    printf("[REPORT] Overall result: %s\n",
           all_checks_passed ? "PASSED" : "FAILED");

    return all_checks_passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
