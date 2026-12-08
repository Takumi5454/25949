#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

static struct termios saved_term;
static volatile sig_atomic_t raw_on = 0;

static void restore_term(void)
{
    if (raw_on) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_term);
        raw_on = 0;
    }
}

static void on_sigint(int sig)
{
    if (raw_on)
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_term);
    _exit(128 + sig);
}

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
        ssize_t n;

        close(pipefd[1]);
        while ((n = read(pipefd[0], buf, sizeof(buf))) > 0) {
            for (ssize_t i = 0; i < n; i++)
                buf[i] = (char)toupper((unsigned char)buf[i]);
            write(STDOUT_FILENO, buf, (size_t)n);
        }
        close(pipefd[0]);
        return 0;
    }

    close(pipefd[0]);

    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &saved_term) == 0) {
        struct termios raw = saved_term;
        struct sigaction sa = {0};

        raw.c_lflag &= ~(ECHO | ICANON);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0) {
            raw_on = 1;
            atexit(restore_term);
            sa.sa_handler = on_sigint;
            sigaction(SIGINT, &sa, NULL);
        }
    }

    printf("Enter text (special chars ignored, Ctrl+D to finish):\n");
    fflush(stdout);

    char line[256];
    size_t len = 0;
    unsigned char c;

    while (read(STDIN_FILENO, &c, 1) == 1) {
        if (c == 4) { /* Ctrl+D */
            break;
        } else if (c == '\n' || c == '\r') {
            if (raw_on)
                write(STDOUT_FILENO, "\n", 1);
            line[len++] = '\n';
            write(pipefd[1], line, len);
            len = 0;
        } else if (c == 8 || c == 127) { /* Backspace */
            if (len > 0) {
                len--;
                if (raw_on)
                    write(STDOUT_FILENO, "\b \b", 3);
            }
        } else if (isalpha(c) || isdigit(c) || c == ' ') {
            if (len < sizeof(line) - 2) {
                line[len++] = (char)c;
                if (raw_on)
                    write(STDOUT_FILENO, &c, 1);
            }
        }
        /* All other characters (special symbols, control keys) are completely ignored. */
    }

    if (len > 0) {
        line[len++] = '\n';
        write(pipefd[1], line, len);
    }

    close(pipefd[1]);
    wait(NULL);
    restore_term();
    return 0;
}
