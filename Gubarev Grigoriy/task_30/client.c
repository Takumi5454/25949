/*
 * Клиент для Unix domain socket:
 * Читает ввод с клавиатуры в сыром режиме (без эха),
 * полностью игнорирует спецсимволы (!@#$%..., Tab) и стрелки (ESC-последовательности).
 * Пропускает только буквы, цифры, пробел, Backspace, Enter и Ctrl+D (выход).
 */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <termios.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"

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

int main(int argc, char **argv)
{
    const char *name = (argc >= 2) ? argv[1] : NULL;

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return 1;
    }

    struct sockaddr_un addr = {0};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(fd);
        return 1;
    }

    /* Отключаем эхо и канонический режим, чтобы спецсимволы и стрелки не попадали на экран */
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

    printf("Connected! Type text (special chars & arrows ignored, Ctrl+D to quit):\n");
    fflush(stdout);

    char line[256];
    size_t len = 0;
    int esc_state = 0; /* 0 = обычный ввод, 1 = пришёл ESC, 2 = внутри ESC [ ... (стрелки) */
    unsigned char c;

    while (read(STDIN_FILENO, &c, 1) == 1) {
        /* Проглатываем ESC-последовательности (стрелки вверх/вниз/влево/вправо, Delete, F-клавиши) */
        if (esc_state == 1) {
            esc_state = (c == '[' || c == 'O') ? 2 : 0;
            continue;
        }
        if (esc_state == 2) {
            if (c < 0x20 || c > 0x3f)
                esc_state = 0; /* финальный байт последовательности (например 'A','B','C','D','~') */
            continue;
        }
        if (c == 27) { /* ESC */
            esc_state = 1;
            continue;
        }

        if (c == 4) { /* Ctrl+D — выход */
            break;
        } else if (c == '\n' || c == '\r') {
            if (raw_on)
                write(STDOUT_FILENO, "\n", 1);
            line[len++] = '\n';
            if (name) {
                char msg[300];
                int mlen = snprintf(msg, sizeof(msg), "[%s] %.*s", name, (int)len, line);
                write(fd, msg, (size_t)mlen);
            } else {
                write(fd, line, len);
            }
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
        /* Все остальные спецсимволы полностью игнорируются */
    }

    close(fd);
    restore_term();
    return 0;
}
