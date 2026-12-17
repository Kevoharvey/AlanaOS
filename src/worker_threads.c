/* AlanaOS - Phase 2: two concurrent worker threads
 * Build: gcc -std=c11 -Wall -Wextra -pthread worker_threads.c -o worker_threads
 * Run:   ./worker_threads
 * Example input (one value per line): 1, 5, 2, 5 -> sum 15 and factorial 120.
 */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WORKER_COUNT 2
enum TaskType { SUM = 1, FACTORIAL, WORD_COUNT };

typedef struct {
    int id;
    enum TaskType type;
    char input[256];
    int success;
} Worker;

static pthread_mutex_t start_lock = PTHREAD_MUTEX_INITIALIZER;

static int count_words(const Worker *worker)
{
    FILE *file = fopen(worker->input, "r");
    if (file == NULL) {
        fprintf(stderr, "Worker %d: cannot open %s\n", worker->id, worker->input);
        return 0;
    }

    unsigned long words = 0;
    int inside_word = 0;
    int ch;
    while ((ch = fgetc(file)) != EOF) {
        if (isspace((unsigned char)ch)) {
            inside_word = 0;
        } else if (!inside_word) {
            ++words;
            inside_word = 1;
        }
    }
    int read_error = ferror(file);
    fclose(file);
    if (read_error) {
        fprintf(stderr, "Worker %d: file read error.\n", worker->id);
        return 0;
    }
    printf("Worker %d: word count = %lu\n", worker->id, words);
    return 1;
}

static int calculate(const Worker *worker)
{
    char *end;
    errno = 0;
    long n = strtol(worker->input, &end, 10);
    if (errno || end == worker->input || *end != '\0') {
        fprintf(stderr, "Worker %d: invalid number.\n", worker->id);
        return 0;
    }

    if (worker->type == SUM) {
        if (n < 1) {
            fprintf(stderr, "Worker %d: N must be positive.\n", worker->id);
            return 0;
        }
        long long sum = 0;
        for (long long i = 1; i <= n; ++i) {
            if (sum > LLONG_MAX - i) {
                fprintf(stderr, "Worker %d: sum overflow.\n", worker->id);
                return 0;
            }
            sum += i;
        }
        printf("Worker %d: sum from 1 to %ld = %lld\n", worker->id, n, sum);
    } else {
        if (n < 0 || n > 20) {
            fprintf(stderr, "Worker %d: factorial needs N from 0 to 20.\n", worker->id);
            return 0;
        }
        unsigned long long result = 1;
        for (long i = 2; i <= n; ++i) {
            result *= i;
        }
        printf("Worker %d: factorial of %ld = %llu\n", worker->id, n, result);
    }
    return 1;
}

static void *worker_main(void *arg)
{
    Worker *worker = arg;

    /* Main holds this lock until both threads have been created. */
    pthread_mutex_lock(&start_lock);
    printf("Worker %d started (PID %ld).\n", worker->id, (long)getpid());
    pthread_mutex_unlock(&start_lock);

    /* Each thread works on its own request outside the lock. */
    if (worker->type == WORD_COUNT) {
        worker->success = count_words(worker);
    } else {
        worker->success = calculate(worker);
    }
    printf("Worker %d | %s\n", worker->id, worker->success ? "COMPLETED" : "FAILED");
    return NULL;
}

static int read_task(Worker *worker)
{
    char choice[8];
    printf("Worker %d - 1. Sum  2. Factorial  3. Word count\n", worker->id);
    printf("Select task: ");
    if (!fgets(choice, sizeof(choice), stdin) || choice[0] < '1' ||
        choice[0] > '3' || strcspn(choice, "\r\n") != 1) {
        return 0;
    }
    worker->type = (enum TaskType)(choice[0] - '0');
    printf("%s", worker->type == WORD_COUNT ? "File path: " : "Enter N: ");
    if (!fgets(worker->input, sizeof(worker->input), stdin)) {
        return 0;
    }
    size_t length = strcspn(worker->input, "\r\n");
    if (length == 0 || (worker->input[length] == '\0' && !feof(stdin))) {
        return 0;
    }
    worker->input[length] = '\0';
    return 1;
}

int main(void)
{
    Worker workers[WORKER_COUNT] = {0};
    pthread_t threads[WORKER_COUNT];
    int started = 0;

    /* Only main reads from the keyboard. */
    for (int i = 0; i < WORKER_COUNT; ++i) {
        workers[i].id = i + 1;
        if (!read_task(&workers[i])) {
            fprintf(stderr, "Invalid input. No tasks started.\n");
            return EXIT_FAILURE;
        }
    }

    pthread_mutex_lock(&start_lock);
    for (int i = 0; i < WORKER_COUNT; ++i) {
        int error = pthread_create(&threads[i], NULL, worker_main, &workers[i]);
        if (error != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(error));
            break;
        }
        ++started;
    }
    pthread_mutex_unlock(&start_lock);

    /* Wait only after starting the workers, so their execution can overlap. */
    int status = started == WORKER_COUNT ? EXIT_SUCCESS : EXIT_FAILURE;
    for (int i = 0; i < started; ++i) {
        int error = pthread_join(threads[i], NULL);
        if (error != 0) {
            fprintf(stderr, "pthread_join: %s\n", strerror(error));
            return EXIT_FAILURE;
        }
        if (!workers[i].success) {
            status = EXIT_FAILURE;
        }
    }
    return status;
}
