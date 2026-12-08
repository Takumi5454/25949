#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    int pipefd[2];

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
        char out[256];
        ssize_t n;

        close(pipefd[1]);
        while ((n = read(pipefd[0], buf, sizeof(buf))) > 0) {
            size_t out_len = 0;
            for (ssize_t i = 0; i < n; i++) {
                unsigned char c = (unsigned char)buf[i];
                /* Ignore special and control characters; keep letters, digits, space, newline. */
                if (isalpha(c))
                    out[out_len++] = (char)toupper(c);
                else if (isdigit(c) || c == ' ' || c == '\n')
                    out[out_len++] = (char)c;
            }
            if (out_len > 0)
                write(STDOUT_FILENO, out, out_len);
        }
        close(pipefd[0]);
        return 0;
    }

    close(pipefd[0]);
    printf("Enter text (Ctrl+D to finish):\n");
    fflush(stdout);

    char line[256];
    while (fgets(line, sizeof(line), stdin) != NULL)
        write(pipefd[1], line, strlen(line));

    close(pipefd[1]);
    wait(NULL);
    return 0;
}
