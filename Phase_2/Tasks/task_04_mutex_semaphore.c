#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WORKER_COUNT 4
#define INCREMENTS_PER_WORKER 1000
#define RESOURCE_LIMIT 2

typedef struct {
    int worker_id;
    int successful;
} WorkerArgs;

static pthread_mutex_t shared_mutex;
static sem_t *resource_semaphore;
static int shared_counter = 0;
static int active_resource_users = 0;
static int peak_resource_users = 0;
static int exceeded_resource_limit = 0;

static const int shared_resource[] = {4, 8, 15, 16, 23, 42};

static int lock_shared_data(void)
{
    int error = pthread_mutex_lock(&shared_mutex);
    if (error != 0) {
        fprintf(stderr, "pthread_mutex_lock: %s\n", strerror(error));
        return -1;
    }
    return 0;
}

static int unlock_shared_data(void)
{
    int error = pthread_mutex_unlock(&shared_mutex);
    if (error != 0) {
        fprintf(stderr, "pthread_mutex_unlock: %s\n", strerror(error));
        return -1;
    }
    return 0;
}

static int use_limited_resource(int worker_id)
{
    while (sem_wait(resource_semaphore) == -1) {
        if (errno == EINTR) {
            continue;
        }
        perror("sem_wait");
        return -1;
    }

    int failed = 0;
    int active_count = 0;
    if (lock_shared_data() == -1) {
        failed = 1;
        goto release_semaphore;
    }

    ++active_resource_users;
    if (active_resource_users > peak_resource_users) {
        peak_resource_users = active_resource_users;
    }
    if (active_resource_users > RESOURCE_LIMIT) {
        exceeded_resource_limit = 1;
    }
    active_count = active_resource_users;

    if (unlock_shared_data() == -1) {
        failed = 1;
        goto release_semaphore;
    }

    long long checksum = 0;
    for (size_t index = 0;
         index < sizeof(shared_resource) / sizeof(shared_resource[0]);
         ++index) {
        checksum += shared_resource[index];
    }
    printf("[Worker %d] Using shared resource (active: %d/%d, checksum: %lld).\n",
           worker_id, active_count, RESOURCE_LIMIT, checksum);

    if (lock_shared_data() == -1) {
        failed = 1;
        goto release_semaphore;
    }
    --active_resource_users;
    if (unlock_shared_data() == -1) {
        failed = 1;
    }

release_semaphore:
    if (sem_post(resource_semaphore) == -1) {
        perror("sem_post");
        failed = 1;
    }
    return failed ? -1 : 0;
}

static void *worker_thread(void *argument)
{
    WorkerArgs *worker = argument;
    worker->successful = 1;
    printf("[Worker %d] Starting %d protected counter increments.\n",
           worker->worker_id, INCREMENTS_PER_WORKER);

    for (int count = 0; count < INCREMENTS_PER_WORKER; ++count) {
        if (lock_shared_data() == -1) {
            worker->successful = 0;
            pthread_exit(NULL);
        }
        ++shared_counter;
        if (unlock_shared_data() == -1) {
            worker->successful = 0;
            pthread_exit(NULL);
        }
    }

    if (use_limited_resource(worker->worker_id) == -1) {
        worker->successful = 0;
    }
    printf("[Worker %d] Finished.\n", worker->worker_id);
    pthread_exit(NULL);
}

int main(void)
{
    pthread_t threads[WORKER_COUNT];
    WorkerArgs workers[WORKER_COUNT];
    int created[WORKER_COUNT] = {0};
    int failed = 0;

    int error = pthread_mutex_init(&shared_mutex, NULL);
    if (error != 0) {
        fprintf(stderr, "pthread_mutex_init: %s\n", strerror(error));
        return EXIT_FAILURE;
    }

    char sem_name[32];
    snprintf(sem_name, sizeof sem_name, "/alana_t4_%ld", (long)getpid());
    resource_semaphore = sem_open(sem_name, O_CREAT | O_EXCL, 0600, RESOURCE_LIMIT);
    if (resource_semaphore == SEM_FAILED) {
        perror("sem_open");
        pthread_mutex_destroy(&shared_mutex);
        return EXIT_FAILURE;
    }
    if (sem_unlink(sem_name) == -1) {
        perror("sem_unlink");
    }

    printf("[Main] Semaphore allows up to %d simultaneous resource users.\n",
           RESOURCE_LIMIT);

    for (int index = 0; index < WORKER_COUNT; ++index) {
        workers[index].worker_id = index + 1;
        workers[index].successful = 0;
        error = pthread_create(&threads[index], NULL, worker_thread,
                               &workers[index]);
        if (error != 0) {
            fprintf(stderr, "pthread_create for Worker %d: %s\n",
                    index + 1, strerror(error));
            failed = 1;
            continue;
        }
        created[index] = 1;
    }

    for (int index = 0; index < WORKER_COUNT; ++index) {
        if (!created[index]) {
            continue;
        }

        error = pthread_join(threads[index], NULL);
        if (error != 0) {
            fprintf(stderr, "pthread_join for Worker %d: %s\n",
                    index + 1, strerror(error));
            failed = 1;
        } else if (!workers[index].successful) {
            fprintf(stderr, "Worker %d did not complete successfully.\n",
                    index + 1);
            failed = 1;
        }
    }

    printf("[Main] Final counter: %d (expected %d).\n",
           shared_counter, WORKER_COUNT * INCREMENTS_PER_WORKER);
    printf("[Main] Peak simultaneous resource users: %d/%d.\n",
           peak_resource_users, RESOURCE_LIMIT);

    if (shared_counter != WORKER_COUNT * INCREMENTS_PER_WORKER ||
        active_resource_users != 0 || exceeded_resource_limit) {
        failed = 1;
    }

    if (sem_close(resource_semaphore) == -1) {
        perror("sem_close");
        failed = 1;
    }
    error = pthread_mutex_destroy(&shared_mutex);
    if (error != 0) {
        fprintf(stderr, "pthread_mutex_destroy: %s\n", strerror(error));
        failed = 1;
    }

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
