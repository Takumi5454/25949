#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static int write_all(int fd, const char *data, size_t length)
{
    while (length > 0) {
        ssize_t written = write(fd, data, length);
        if (written == -1) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        data += written;
        length -= (size_t)written;
    }
    return 0;
}

/*
 * Parent writes mixed-case text into a pipe; child reads from the pipe,
 * converts each character to uppercase with toupper(), and prints to stdout.
 */
int main(int argc, char **argv)
{
    int pipefd[2];
    pid_t pid;
    const char *message = "Hello World! Mixed Case Text 123.\n";

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [text]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2)
        message = argv[1];

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    fflush(stdout);
    pid = fork();
    if (pid < 0) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        char buf[256];
        ssize_t n;

        /* Close unused write end so read() sees EOF when the parent finishes. */
        close(pipefd[1]);

        while ((n = read(pipefd[0], buf, sizeof(buf))) != 0) {
            if (n == -1) {
                if (errno == EINTR)
                    continue;
                perror("read");
                close(pipefd[0]);
                _exit(EXIT_FAILURE);
            }
            for (ssize_t i = 0; i < n; ++i)
                buf[i] = (char)toupper((unsigned char)buf[i]);
            if (write_all(STDOUT_FILENO, buf, (size_t)n) == -1) {
                perror("write");
                close(pipefd[0]);
                _exit(EXIT_FAILURE);
            }
        }
        if (argc == 2)
            write_all(STDOUT_FILENO, "\n", 1);

        close(pipefd[0]);
        _exit(EXIT_SUCCESS);
    }

    /* Parent: close unused read end, send text, then close write end to signal EOF. */
    close(pipefd[0]);
    if (write_all(pipefd[1], message, strlen(message)) == -1)
        perror("write");
    close(pipefd[1]);

    while (waitpid(pid, NULL, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}
