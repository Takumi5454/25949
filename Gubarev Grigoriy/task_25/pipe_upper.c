#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int pipefd[2];
    const char *text = (argc >= 2) ? argv[1] : "Hello World! Mixed Case 123.\n";

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        char buf[256];
        ssize_t n;

        close(pipefd[1]);
        while ((n = read(pipefd[0], buf, sizeof(buf))) > 0) {
            for (ssize_t i = 0; i < n; i++)
                buf[i] = (char)toupper((unsigned char)buf[i]);
            write(STDOUT_FILENO, buf, (size_t)n);
        }
        if (argc >= 2)
            write(STDOUT_FILENO, "\n", 1);
        close(pipefd[0]);
        return 0;
    }

    close(pipefd[0]);
    write(pipefd[1], text, strlen(text));
    close(pipefd[1]);
    wait(NULL);
    return 0;
}
