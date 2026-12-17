#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define WORKER_COUNT 2

typedef enum {
    TASK_SUM,
    TASK_FACTORIAL
} TaskType;

typedef struct {
    int task_id;
    TaskType type;
    int input;
} TaskMessage;

typedef struct {
    int task_id;
    pid_t worker_pid;
    long long result;
    int success;
} ResultMessage;

static int close_fd(int *fd, const char *description)
{
    if (*fd < 0) {
        return 0;
    }

    int value = *fd;
    *fd = -1;
    if (close(value) == -1) {
        perror(description);
        return -1;
    }
    return 0;
}

static void close_all_pipes(int requests[WORKER_COUNT][2],
                            int responses[WORKER_COUNT][2])
{
    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        close_fd(&requests[worker][0], "close request pipe");
        close_fd(&requests[worker][1], "close request pipe");
        close_fd(&responses[worker][0], "close response pipe");
        close_fd(&responses[worker][1], "close response pipe");
    }
}

static int write_all(int fd, const void *data, size_t size)
{
    const unsigned char *bytes = data;
    size_t written = 0;

    while (written < size) {
        ssize_t amount = write(fd, bytes + written, size - written);
        if (amount > 0) {
            written += (size_t)amount;
        } else if (amount == -1 && errno == EINTR) {
            continue;
        } else {
            if (amount == -1) {
                perror("write");
            } else {
                fprintf(stderr, "write made no progress.\n");
            }
            return -1;
        }
    }
    return 0;
}

static int read_all(int fd, void *data, size_t size)
{
    unsigned char *bytes = data;
    size_t received = 0;

    while (received < size) {
        ssize_t amount = read(fd, bytes + received, size - received);
        if (amount > 0) {
            received += (size_t)amount;
        } else if (amount == -1 && errno == EINTR) {
            continue;
        } else {
            if (amount == -1) {
                perror("read");
            } else {
                fprintf(stderr, "Unexpected end of pipe while reading a message.\n");
            }
            return -1;
        }
    }
    return 0;
}

static int calculate_task(const TaskMessage *task, long long *result)
{
    if (task->task_id <= 0 || result == NULL) {
        return 0;
    }

    if (task->type == TASK_SUM && task->input >= 1 &&
        task->input <= 1000000) {
        *result = 0;
        for (int value = 1; value <= task->input; ++value) {
            *result += value;
        }
        return 1;
    }

    if (task->type == TASK_FACTORIAL && task->input >= 0 &&
        task->input <= 20) {
        *result = 1;
        for (int value = 2; value <= task->input; ++value) {
            *result *= value;
        }
        return 1;
    }

    return 0;
}

static void worker_process(int requests[WORKER_COUNT][2],
                           int responses[WORKER_COUNT][2],
                           int worker_index)
{
    int close_error = 0;
    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        close_error |= close_fd(&requests[worker][1],
                                "worker close request write end");
        close_error |= close_fd(&responses[worker][0],
                                "worker close response read end");
        if (worker != worker_index) {
            close_error |= close_fd(&requests[worker][0],
                                    "worker close unrelated request end");
            close_error |= close_fd(&responses[worker][1],
                                    "worker close unrelated response end");
        }
    }
    if (close_error != 0) {
        _exit(EXIT_FAILURE);
    }

    TaskMessage task;
    if (read_all(requests[worker_index][0], &task, sizeof(task)) == -1) {
        _exit(EXIT_FAILURE);
    }
    close_error = close_fd(&requests[worker_index][0],
                           "worker close request read end");

    ResultMessage result = {
        .task_id = task.task_id,
        .worker_pid = getpid(),
        .result = 0,
        .success = 0
    };
    result.success = calculate_task(&task, &result.result);

    printf("[Worker %d] PID: %ld | PPID: %ld | Task: %d | Input: %d\n",
           worker_index + 1, (long)getpid(), (long)getppid(),
           task.task_id, task.input);
    if (result.success) {
        printf("[Worker %d] Result: %lld\n",
               worker_index + 1, result.result);
    }

    if (close_error != 0 ||
        write_all(responses[worker_index][1], &result, sizeof(result)) == -1) {
        close_fd(&responses[worker_index][1],
                 "worker close response write end");
        _exit(EXIT_FAILURE);
    }

    if (close_fd(&responses[worker_index][1],
                 "worker close response write end") == -1) {
        _exit(EXIT_FAILURE);
    }
    _exit(result.success ? EXIT_SUCCESS : EXIT_FAILURE);
}

int main(void)
{
    int requests[WORKER_COUNT][2];
    int responses[WORKER_COUNT][2];
    pid_t child_pids[WORKER_COUNT] = {-1, -1};
    int received_result[WORKER_COUNT] = {0};
    int successful_children[WORKER_COUNT] = {0};
    const TaskMessage tasks[WORKER_COUNT] = {
        {101, TASK_SUM, 10},
        {102, TASK_FACTORIAL, 6}
    };
    const long long expected_results[WORKER_COUNT] = {55, 720};
    int failed = 0;

    (void)setvbuf(stdout, NULL, _IOLBF, 0);
    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        requests[worker][0] = -1;
        requests[worker][1] = -1;
        responses[worker][0] = -1;
        responses[worker][1] = -1;
    }

    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal SIGPIPE");
        return EXIT_FAILURE;
    }

    puts("=== AlanaOS Pipe IPC Demo ===");
    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        if (pipe(requests[worker]) == -1) {
            perror("pipe request");
            close_all_pipes(requests, responses);
            return EXIT_FAILURE;
        }
        if (pipe(responses[worker]) == -1) {
            perror("pipe response");
            close_all_pipes(requests, responses);
            return EXIT_FAILURE;
        }
    }

    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        fflush(NULL);
        pid_t child_pid = fork();
        if (child_pid == -1) {
            perror("fork");
            failed = 1;
            continue;
        }
        if (child_pid == 0) {
            worker_process(requests, responses, worker);
            _exit(EXIT_FAILURE);
        }

        child_pids[worker] = child_pid;
        printf("[Parent] Created Worker %d, PID: %ld\n",
               worker + 1, (long)child_pid);
    }

    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        failed |= close_fd(&requests[worker][0],
                           "parent close request read end") != 0;
        failed |= close_fd(&responses[worker][1],
                           "parent close response write end") != 0;
    }

    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        if (child_pids[worker] > 0 &&
            write_all(requests[worker][1], &tasks[worker],
                      sizeof(tasks[worker])) == 0) {
            printf("[Parent] Sent task %d to Worker %d.\n",
                   tasks[worker].task_id, worker + 1);
        } else if (child_pids[worker] > 0) {
            failed = 1;
        }
        failed |= close_fd(&requests[worker][1],
                           "parent close request write end") != 0;
    }

    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        if (child_pids[worker] > 0) {
            ResultMessage result;
            if (read_all(responses[worker][0], &result, sizeof(result)) == 0) {
                printf("[Parent] Received task %d from PID %ld: %lld\n",
                       result.task_id, (long)result.worker_pid, result.result);
                received_result[worker] =
                    result.task_id == tasks[worker].task_id &&
                    result.worker_pid == child_pids[worker] &&
                    result.result == expected_results[worker] &&
                    result.success;
                if (!received_result[worker]) {
                    fprintf(stderr, "Worker %d returned an incorrect result.\n",
                            worker + 1);
                    failed = 1;
                }
            } else {
                failed = 1;
            }
        }
        failed |= close_fd(&responses[worker][0],
                           "parent close response read end") != 0;
    }

    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        if (child_pids[worker] <= 0) {
            continue;
        }

        int status;
        pid_t waited;
        do {
            waited = waitpid(child_pids[worker], &status, 0);
        } while (waited == -1 && errno == EINTR);

        if (waited == -1) {
            perror("waitpid");
            failed = 1;
        } else if (WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS) {
            successful_children[worker] = 1;
            printf("[Parent] Collected Worker %d, PID %ld.\n",
                   worker + 1, (long)child_pids[worker]);
        } else {
            fprintf(stderr, "Worker %d did not exit successfully.\n",
                    worker + 1);
            failed = 1;
        }
    }

    close_all_pipes(requests, responses);
    for (int worker = 0; worker < WORKER_COUNT; ++worker) {
        if (!received_result[worker] || !successful_children[worker]) {
            failed = 1;
        }
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
