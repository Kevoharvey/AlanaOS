#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define TASK_COUNT 4
#define WORKER_FAILURE_CODE 7
#define EXEC_FAILURE_CODE 127
#define WORK_SECONDS 1.25
#define NO_EXIT_CODE (-1)

typedef enum {
    STATUS_PENDING,
    STATUS_RUNNING,
    STATUS_COMPLETED,
    STATUS_FAILED,
    STATUS_TERMINATED
} ExecutionStatus;

typedef enum {
    COLLECTION_NOT_STARTED,
    COLLECTION_PENDING,
    COLLECTION_COLLECTED,
    COLLECTION_NOT_CREATED,
    COLLECTION_ERROR
} CollectionStatus;

typedef struct {
    int task_id;
    pid_t pid;
    pid_t parent_pid;
    ExecutionStatus execution_status;
    int exit_code;
    int termination_signal;
    CollectionStatus collection_status;

    /* Integration details associated with the required tracking fields. */
    const char *task_name;
    const char *worker_mode;
    int force_exec_failure;
} ProcessInfo;

static const char *execution_status_name(ExecutionStatus status)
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

static const char *collection_status_name(CollectionStatus status)
{
    switch (status) {
    case COLLECTION_NOT_STARTED:
        return "NOT STARTED";
    case COLLECTION_PENDING:
        return "PENDING";
    case COLLECTION_COLLECTED:
        return "COLLECTED";
    case COLLECTION_NOT_CREATED:
        return "NOT CREATED";
    case COLLECTION_ERROR:
        return "ERROR";
    }
    return "UNKNOWN";
}

static void print_process_table(const char *heading,
                                const ProcessInfo processes[TASK_COUNT])
{
    printf("\n=== %s ===\n", heading);
    printf("%-8s %-8s %-8s %-12s %-10s %-8s %-14s %s\n",
           "TASK ID", "PID", "PPID", "STATUS", "EXIT CODE", "SIGNAL",
           "COLLECTION", "TASK");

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

        printf("%-8d %-8s %-8ld %-12s %-10s %-8s %-14s %s\n",
               process->task_id, pid_text, (long)process->parent_pid,
               execution_status_name(process->execution_status),
               exit_code_text, signal_text,
               collection_status_name(process->collection_status),
               process->task_name);
    }
}

static double elapsed_seconds(const struct timespec *start,
                              const struct timespec *end)
{
    return (double)(end->tv_sec - start->tv_sec) +
           (double)(end->tv_nsec - start->tv_nsec) / 1000000000.0;
}

static int run_long_calculation(void)
{
    struct timespec start;
    struct timespec current;
    volatile uint64_t checksum = 0;
    uint64_t iterations = 0;

    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {
        perror("[WORKER] clock_gettime failed");
        return EXIT_FAILURE;
    }
    current = start;

    do {
        checksum += (iterations % 97U) + 1U;
        ++iterations;
        if ((iterations & 0x3fffU) == 0U &&
            clock_gettime(CLOCK_MONOTONIC, &current) == -1) {
            perror("[WORKER] clock_gettime failed");
            return EXIT_FAILURE;
        }
    } while (elapsed_seconds(&start, &current) < WORK_SECONDS);

    printf("[WORKER] Long calculation finished | iterations: %llu | checksum: %llu\n",
           (unsigned long long)iterations,
           (unsigned long long)checksum);
    return EXIT_SUCCESS;
}

static int run_worker_mode(int argc, char *argv[])
{
    if (argc != 5) {
        fprintf(stderr,
                "[WORKER] Usage: %s --worker <mode> <task-id> <expected-pid>\n",
                argv[0]);
        return 120;
    }

    char *task_end = NULL;
    errno = 0;
    long task_id = strtol(argv[3], &task_end, 10);
    if (errno != 0 || task_end == argv[3] || *task_end != '\0') {
        fprintf(stderr, "[WORKER] Invalid task ID: %s\n", argv[3]);
        return 120;
    }

    char *pid_end = NULL;
    errno = 0;
    long expected_pid = strtol(argv[4], &pid_end, 10);
    if (errno != 0 || pid_end == argv[4] || *pid_end != '\0' ||
        expected_pid <= 0) {
        fprintf(stderr, "[WORKER] Invalid expected PID: %s\n", argv[4]);
        return 120;
    }

    pid_t actual_pid = getpid();
    pid_t parent_pid = getppid();
    int pid_preserved = (long)actual_pid == expected_pid;
    printf("[WORKER] Task %ld mode=%s | PID after exec: %ld | PPID: %ld | expected PID: %ld | PID preserved: %s\n",
           task_id, argv[2], (long)actual_pid, (long)parent_pid,
           expected_pid, pid_preserved ? "YES" : "NO");
    fflush(stdout);

    if (!pid_preserved) {
        return 120;
    }

    if (strcmp(argv[2], "long") == 0 && task_id == 1) {
        return run_long_calculation();
    }

    if (strcmp(argv[2], "fail") == 0 && task_id == 2) {
        unsigned long sum = 0;
        for (unsigned int value = 1; value <= 100; ++value) {
            sum += value;
        }
        printf("[WORKER] Failure demonstration calculated sum 1..100 = %lu; returning %d.\n",
               sum, WORKER_FAILURE_CODE);
        return WORKER_FAILURE_CODE;
    }

    if (strcmp(argv[2], "signal") == 0 && task_id == 3) {
        unsigned long factorial = 1;
        for (unsigned int value = 2; value <= 10; ++value) {
            factorial *= value;
        }
        printf("[WORKER] Signal demonstration calculated 10! = %lu; sending SIGTERM.\n",
               factorial);
        fflush(stdout);
        if (kill(getpid(), SIGTERM) == -1) {
            perror("[WORKER] kill failed");
            return 121;
        }
        return 121;
    }

    fprintf(stderr, "[WORKER] Unknown mode/task combination: %s / %ld\n",
            argv[2], task_id);
    return 120;
}

static void launch_worker(const ProcessInfo *process,
                          const char *executable_path)
{
    pid_t child_pid = getpid();
    printf("[CHILD] Task %d before execvp() | PID: %ld | PPID: %ld\n",
           process->task_id, (long)child_pid, (long)getppid());

    if (process->force_exec_failure) {
        char *const bad_args[] = {
            "alanaos_missing_worker_for_phase1_integration", NULL
        };
        printf("[CHILD] Demonstrating execvp() failure for Task %d.\n",
               process->task_id);
        fflush(stdout);
        execvp(bad_args[0], bad_args);
        perror("[CHILD] execvp failed");
        _exit(EXEC_FAILURE_CODE);
    }

    char task_id_text[24];
    char expected_pid_text[24];
    (void)snprintf(task_id_text, sizeof(task_id_text), "%d",
                   process->task_id);
    (void)snprintf(expected_pid_text, sizeof(expected_pid_text), "%ld",
                   (long)child_pid);

    char *const worker_args[] = {
        (char *)executable_path,
        "--worker",
        (char *)process->worker_mode,
        task_id_text,
        expected_pid_text,
        NULL
    };
    printf("[CHILD] execvp() launching worker mode '%s' in %s.\n",
           process->worker_mode, executable_path);
    fflush(stdout);
    execvp(executable_path, worker_args);

    perror("[CHILD] execvp worker failed");
    _exit(EXEC_FAILURE_CODE);
}

static void record_wait_status(ProcessInfo *process, int wait_status)
{
    if (WIFEXITED(wait_status)) {
        process->exit_code = WEXITSTATUS(wait_status);
        process->execution_status = process->exit_code == EXIT_SUCCESS
                                        ? STATUS_COMPLETED
                                        : STATUS_FAILED;
        printf("[PARENT] Task %d PID %ld exited normally with code %d.\n",
               process->task_id, (long)process->pid, process->exit_code);
    } else if (WIFSIGNALED(wait_status)) {
        process->exit_code = NO_EXIT_CODE;
        process->termination_signal = WTERMSIG(wait_status);
        process->execution_status = STATUS_TERMINATED;
        printf("[PARENT] Task %d PID %ld terminated by signal %d.\n",
               process->task_id, (long)process->pid,
               process->termination_signal);
    } else {
        process->exit_code = NO_EXIT_CODE;
        process->execution_status = STATUS_FAILED;
        printf("[PARENT] Task %d PID %ld had an unexpected wait status.\n",
               process->task_id, (long)process->pid);
    }

    process->collection_status = COLLECTION_COLLECTED;
}

static int check_nonblocking(ProcessInfo *process)
{
    int wait_status;
    pid_t result;

    do {
        result = waitpid(process->pid, &wait_status, WNOHANG);
    } while (result == -1 && errno == EINTR);

    if (result == 0) {
        printf("[PARENT] WNOHANG: Task %d PID %ld is still running; parent did not block.\n",
               process->task_id, (long)process->pid);
        return 1;
    }

    if (result == process->pid) {
        printf("[PARENT] WNOHANG: Task %d finished before the check.\n",
               process->task_id);
        record_wait_status(process, wait_status);
        return 0;
    }

    perror("[PARENT] waitpid(WNOHANG) failed");
    process->collection_status = COLLECTION_ERROR;
    process->execution_status = STATUS_FAILED;
    return -1;
}

static int collect_child(ProcessInfo *process)
{
    int wait_status;
    pid_t result;

    printf("[PARENT] Blocking waitpid() for Task %d PID %ld.\n",
           process->task_id, (long)process->pid);
    do {
        result = waitpid(process->pid, &wait_status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1) {
        perror("[PARENT] waitpid failed");
        process->collection_status = COLLECTION_ERROR;
        process->execution_status = STATUS_FAILED;
        return -1;
    }

    record_wait_status(process, wait_status);
    return 0;
}

static int expected_outcome_matches(const ProcessInfo *process)
{
    switch (process->task_id) {
    case 1:
        return process->execution_status == STATUS_COMPLETED &&
               process->exit_code == EXIT_SUCCESS;
    case 2:
        return process->execution_status == STATUS_FAILED &&
               process->exit_code == WORKER_FAILURE_CODE;
    case 3:
        return process->execution_status == STATUS_TERMINATED &&
               process->termination_signal == SIGTERM;
    case 4:
        return process->execution_status == STATUS_FAILED &&
               process->exit_code == EXEC_FAILURE_CODE;
    default:
        return 0;
    }
}

static void print_summary(const ProcessInfo processes[TASK_COUNT],
                          int nonblocking_passed, int fork_errors,
                          int wait_errors)
{
    int created = 0;
    int completed = 0;
    int failed = 0;
    int signal_terminated = 0;
    int collected = 0;
    int expected_outcomes = 0;

    for (int index = 0; index < TASK_COUNT; ++index) {
        const ProcessInfo *process = &processes[index];
        if (process->pid > 0) {
            ++created;
        }
        if (process->execution_status == STATUS_COMPLETED) {
            ++completed;
        } else if (process->execution_status == STATUS_FAILED) {
            ++failed;
        } else if (process->execution_status == STATUS_TERMINATED) {
            ++signal_terminated;
        }
        if (process->collection_status == COLLECTION_COLLECTED) {
            ++collected;
        }
        if (expected_outcome_matches(process)) {
            ++expected_outcomes;
        }
    }

    int all_collected = collected == created;
    int passed = !fork_errors && !wait_errors &&
                 created == TASK_COUNT && all_collected &&
                 expected_outcomes == TASK_COUNT && nonblocking_passed;

    printf("\n=== FINAL SUMMARY ===\n");
    printf("Total Processes: %d\n", TASK_COUNT);
    printf("Created Processes: %d\n", created);
    printf("Completed Processes: %d\n", completed);
    printf("Failed Processes: %d\n", failed);
    printf("Signal-Terminated Processes: %d\n", signal_terminated);
    printf("Collected Processes: %d\n", collected);
    printf("WNOHANG Check: %s\n", nonblocking_passed ? "PASSED" : "FAILED");
    printf("Expected Scenarios: %d/%d\n", expected_outcomes, TASK_COUNT);
    printf("Overall Result: %s\n", passed ? "PASSED" : "FAILED");
}

static int run_parent(const char *executable_path)
{
    pid_t parent_pid = getpid();
    ProcessInfo processes[TASK_COUNT] = {0};
    static const char *task_names[TASK_COUNT] = {
        "long successful worker",
        "nonzero worker exit",
        "signal-terminated worker",
        "execvp failure"
    };
    static const char *worker_modes[TASK_COUNT] = {
        "long", "fail", "signal", NULL
    };
    int fork_errors = 0;
    int wait_errors = 0;
    int nonblocking_passed = 0;

    for (int index = 0; index < TASK_COUNT; ++index) {
        processes[index].task_id = index + 1;
        processes[index].parent_pid = parent_pid;
        processes[index].execution_status = STATUS_PENDING;
        processes[index].exit_code = NO_EXIT_CODE;
        processes[index].collection_status = COLLECTION_NOT_STARTED;
        processes[index].task_name = task_names[index];
        processes[index].worker_mode = worker_modes[index];
        processes[index].force_exec_failure = index == TASK_COUNT - 1;
    }

    printf("[MAIN] Phase 1 integrated manager started | PID: %ld\n",
           (long)parent_pid);
    printf("[MAIN] Worker executable path: %s\n", executable_path);
    print_process_table("INITIAL PROCESS RECORDS", processes);

    for (int index = 0; index < TASK_COUNT; ++index) {
        ProcessInfo *process = &processes[index];
        printf("[PARENT] Creating Task %d (%s).\n",
               process->task_id, process->task_name);
        fflush(NULL);

        pid_t fork_result = fork();
        if (fork_result == -1) {
            perror("[PARENT] fork failed");
            process->execution_status = STATUS_FAILED;
            process->collection_status = COLLECTION_NOT_CREATED;
            ++fork_errors;
            continue;
        }

        if (fork_result == 0) {
            launch_worker(process, executable_path);
            _exit(EXIT_FAILURE);
        }

        process->pid = fork_result;
        process->execution_status = STATUS_RUNNING;
        process->collection_status = COLLECTION_PENDING;
        printf("[PARENT] Recorded Task %d PID %ld | PPID: %ld\n",
               process->task_id, (long)process->pid,
               (long)process->parent_pid);
    }

    print_process_table("AFTER FORK AND EXEC LAUNCH", processes);

    int nonblocking_result = 0;
    if (processes[0].pid > 0) {
        nonblocking_result = check_nonblocking(&processes[0]);
        nonblocking_passed = nonblocking_result == 1;
        if (nonblocking_result < 0) {
            ++wait_errors;
        }
    } else {
        printf("[PARENT] WNOHANG check skipped because Task 1 was not created.\n");
    }

    for (int index = 0; index < TASK_COUNT; ++index) {
        ProcessInfo *process = &processes[index];
        if (process->pid <= 0 ||
            process->collection_status == COLLECTION_COLLECTED) {
            continue;
        }
        if (collect_child(process) == -1) {
            ++wait_errors;
        }
    }

    print_process_table("FINAL PROCESS TRACKING TABLE", processes);
    print_summary(processes, nonblocking_passed, fork_errors, wait_errors);

    int collected = 0;
    for (int index = 0; index < TASK_COUNT; ++index) {
        if (processes[index].collection_status == COLLECTION_COLLECTED) {
            ++collected;
        }
    }

    int all_expected = 1;
    for (int index = 0; index < TASK_COUNT; ++index) {
        if (!expected_outcome_matches(&processes[index])) {
            all_expected = 0;
        }
    }

    return !fork_errors && !wait_errors && collected == TASK_COUNT &&
                   nonblocking_passed && all_expected
               ? EXIT_SUCCESS
               : EXIT_FAILURE;
}

int main(int argc, char *argv[])
{
    (void)setvbuf(stdout, NULL, _IOLBF, 0);

    if (argc > 1 && strcmp(argv[1], "--worker") == 0) {
        return run_worker_mode(argc, argv);
    }

    if (argc != 1) {
        fprintf(stderr, "Usage: %s [--worker <mode> <task-id> <expected-pid>]\n",
                argv[0]);
        return EXIT_FAILURE;
    }

    return run_parent(argv[0]);
}
