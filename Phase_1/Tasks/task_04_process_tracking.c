#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define TASK_COUNT 3
#define EXIT_CODE_NOT_AVAILABLE (-1)
#define INTENTIONAL_FAILURE_CODE 5

typedef enum {
    STATUS_PENDING,
    STATUS_RUNNING,
    STATUS_COMPLETED,
    STATUS_FAILED,
    STATUS_TERMINATED
} ExecutionStatus;

typedef struct {
    int task_id;
    const char *task_name;
    pid_t pid;
    pid_t parent_pid;
    ExecutionStatus execution_status;
    int exit_code;
    int termination_signal;
    int collected;
} ProcessInfo;

static const char *status_name(ExecutionStatus status)
{
    switch (status) {
    case STATUS_PENDING:
        return "PENDING";
    case STATUS_RUNNING:
        return "RUNNING";
    case STATUS_COMPLETED:
        return "COMPLETED";
    case STATUS_FAILED:
        return "FAILED";
    case STATUS_TERMINATED:
        return "TERMINATED";
    }
    return "UNKNOWN";
}

static void pause_for(unsigned int seconds)
{
    unsigned int remaining = seconds;
    while (remaining > 0) {
        remaining = sleep(remaining);
    }
}

static void execute_child_task(int task_id, const char *task_name)
{
    printf("[CHILD] Task %d (%s) started | PID: %ld | Parent PID: %ld\n",
           task_id, task_name, (long)getpid(), (long)getppid());
    fflush(stdout);

    if (task_id == 1) {
        int sum = 0;
        for (int value = 1; value <= 10; ++value) {
            sum += value;
        }
        printf("[CHILD] Task 1 calculated the sum from 1 to 10: %d\n", sum);
        fflush(stdout);
        _exit(EXIT_SUCCESS);
    }

    if (task_id == 2) {
        pause_for(2);
        printf("[CHILD] Task 2 is returning intentional failure code %d.\n",
               INTENTIONAL_FAILURE_CODE);
        fflush(stdout);
        _exit(INTENTIONAL_FAILURE_CODE);
    }

    pause_for(3);
    printf("[CHILD] Task 3 is sending SIGTERM to PID %ld.\n", (long)getpid());
    fflush(stdout);
    if (kill(getpid(), SIGTERM) == -1) {
        perror("[CHILD] kill failed");
        _exit(EXIT_FAILURE);
    }

    _exit(EXIT_FAILURE);
}

static void print_process_table(const char *title,
                                const ProcessInfo processes[TASK_COUNT])
{
    printf("\n=== %s ===\n", title);
    printf("%-8s %-8s %-8s %-12s %-10s %-8s %s\n",
           "TASK ID", "PID", "PPID", "STATUS", "EXIT CODE", "SIGNAL",
           "TASK");

    for (int index = 0; index < TASK_COUNT; ++index) {
        const ProcessInfo *process = &processes[index];
        char pid_text[24];
        char exit_code_text[24];
        char signal_text[24];

        if (process->pid > 0) {
            (void)snprintf(pid_text, sizeof(pid_text), "%ld",
                           (long)process->pid);
        } else {
            (void)snprintf(pid_text, sizeof(pid_text), "-");
        }

        if (process->exit_code >= 0) {
            (void)snprintf(exit_code_text, sizeof(exit_code_text), "%d",
                           process->exit_code);
        } else {
            (void)snprintf(exit_code_text, sizeof(exit_code_text), "N/A");
        }

        if (process->termination_signal > 0) {
            (void)snprintf(signal_text, sizeof(signal_text), "%d",
                           process->termination_signal);
        } else {
            (void)snprintf(signal_text, sizeof(signal_text), "-");
        }

        printf("%-8d %-8s %-8ld %-12s %-10s %-8s %s\n",
               process->task_id, pid_text, (long)process->parent_pid,
               status_name(process->execution_status), exit_code_text,
               signal_text, process->task_name);
    }
}

static int expected_outcome_recorded(const ProcessInfo *process)
{
    switch (process->task_id) {
    case 1:
        return process->execution_status == STATUS_COMPLETED &&
               process->exit_code == EXIT_SUCCESS;
    case 2:
        return process->execution_status == STATUS_FAILED &&
               process->exit_code == INTENTIONAL_FAILURE_CODE;
    case 3:
        return process->execution_status == STATUS_TERMINATED &&
               process->termination_signal == SIGTERM;
    default:
        return 0;
    }
}

int main(void)
{
    pid_t parent_pid = getpid();
    ProcessInfo processes[TASK_COUNT] = {
        {1, "sum calculation", 0, parent_pid, STATUS_PENDING,
         EXIT_CODE_NOT_AVAILABLE, 0, 0},
        {2, "nonzero exit demonstration", 0, parent_pid, STATUS_PENDING,
         EXIT_CODE_NOT_AVAILABLE, 0, 0},
        {3, "signal termination demonstration", 0, parent_pid, STATUS_PENDING,
         EXIT_CODE_NOT_AVAILABLE, 0, 0}
    };
    int fork_errors = 0;
    int wait_errors = 0;

    (void)setvbuf(stdout, NULL, _IOLBF, 0);
    printf("[MAIN] Process tracker started | Parent PID: %ld\n",
           (long)parent_pid);
    print_process_table("INITIAL TASKS", processes);

    for (int index = 0; index < TASK_COUNT; ++index) {
        ProcessInfo *process = &processes[index];
        printf("[PARENT] Creating Task %d (%s).\n",
               process->task_id, process->task_name);
        fflush(NULL);

        pid_t fork_result = fork();
        if (fork_result == -1) {
            perror("[PARENT] fork failed");
            process->execution_status = STATUS_FAILED;
            ++fork_errors;
            continue;
        }

        if (fork_result == 0) {
            execute_child_task(process->task_id, process->task_name);
        }

        process->pid = fork_result;
        process->execution_status = STATUS_RUNNING;
        printf("[PARENT] Tracking Task %d | fork() returned PID %ld | PPID: %ld\n",
               process->task_id, (long)process->pid,
               (long)process->parent_pid);
    }

    print_process_table("AFTER PROCESS CREATION", processes);

    for (int index = 0; index < TASK_COUNT; ++index) {
        ProcessInfo *process = &processes[index];
        if (process->pid <= 0) {
            continue;
        }

        int wait_status;
        pid_t result;
        do {
            result = waitpid(process->pid, &wait_status, 0);
        } while (result == -1 && errno == EINTR);

        if (result == -1) {
            perror("[PARENT] waitpid failed");
            process->execution_status = STATUS_FAILED;
            ++wait_errors;
            continue;
        }

        process->collected = 1;

        if (WIFEXITED(wait_status)) {
            process->exit_code = WEXITSTATUS(wait_status);
            process->execution_status = process->exit_code == EXIT_SUCCESS
                                            ? STATUS_COMPLETED
                                            : STATUS_FAILED;
        } else if (WIFSIGNALED(wait_status)) {
            process->termination_signal = WTERMSIG(wait_status);
            process->execution_status = STATUS_TERMINATED;
        } else {
            process->execution_status = STATUS_FAILED;
        }
    }

    print_process_table("FINAL PROCESS TRACKING TABLE", processes);

    int expected_records = 0;
    int collected_records = 0;
    for (int index = 0; index < TASK_COUNT; ++index) {
        if (processes[index].pid > 0 && processes[index].collected) {
            ++collected_records;
        }
        if (expected_outcome_recorded(&processes[index])) {
            ++expected_records;
        }
    }

    printf("\n[REPORT] Process records with expected outcomes: %d/%d\n",
           expected_records, TASK_COUNT);
    printf("[REPORT] Created children collected: %d/%d\n",
           collected_records, TASK_COUNT - fork_errors);
    printf("[REPORT] Overall result: %s\n",
           expected_records == TASK_COUNT && fork_errors == 0 && wait_errors == 0
               ? "PASSED"
               : "FAILED");

    return expected_records == TASK_COUNT && fork_errors == 0 && wait_errors == 0
               ? EXIT_SUCCESS
               : EXIT_FAILURE;
}
