#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <unistd.h>

#include "../../include/process_execution.h"

pid_t execute_task(int task_id, char *args[]) {

    // Flush parent output before fork copies the output buffer.
    fflush(stdout);

    pid_t pid = fork();

    if (pid < 0) {
        perror("[ERROR] Fork failed");
        return -1;
    }

    if (pid == 0) {
        // getpid() is this child's ID; getppid() is the parent that forked it.
        printf("[STARTED] Task %d | PID: %ld | Parent PID: %ld\n",
               task_id, (long) getpid(), (long) getppid());
        fflush(stdout);

        execvp(args[0], args);

        // execvp only returns if the program could not be started.
        perror("[ERROR] execvp failed");
        _exit(127);
    }

    // The parent gives the PID to main so it can monitor the child.
    return pid;
}
