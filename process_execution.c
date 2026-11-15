#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>

int main() {

    pid_t pid;

    printf("Parent Process Started\n");


    pid = fork();

    if (pid < 0) {
        perror("Fork failed");
        return 1;
    }

    else if (pid == 0) {

        printf("Child Process Created\n");
        printf("Child PID: %d\n", getpid());

        char *args[] = {
            "echo",
            "Task is executing successfully!",
            NULL
        };

        execvp(args[0], args);

        perror("execvp failed");
        exit(1);
    }

    else {

        printf("Child process created successfully.\n");
        printf("Child PID: %d\n", pid);
    }

    return 0;
}

