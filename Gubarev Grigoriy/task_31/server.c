/*
 * ЗАДАЧА 31 — Много клиентов через poll() (посимвольно раз в 1 сек)
 * Клиент 1 (нечётные): маленькая буква -> "peep 1", большая -> молчит.
 * Клиент 2 (чётные):   большая буква -> "peep 2", маленькая -> молчит.
 */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 32

static volatile sig_atomic_t stop = 0;

static void on_sigint(int sig)
{
    (void)sig;
    stop = 1;
}

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

int main(void)
{
    struct sigaction sa = {0};
    sa.sa_handler = on_sigint;
    sigaction(SIGINT, &sa, NULL);

    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    unlink(SOCKET_PATH);

    struct sockaddr_un addr = {0};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }
    if (listen(server_fd, 16) == -1) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    struct pollfd fds[MAX_CLIENTS + 1];
    int client_id[MAX_CLIENTS + 1];
    long long next_read_ms[MAX_CLIENTS + 1];
    nfds_t nfds = 1;
    int next_id = 1;

    fds[0].fd = server_fd;
    fds[0].events = POLLIN;

    printf("[SERVER] Poll server on %s (1 char/sec per client, Ctrl+C to stop)...\n", SOCKET_PATH);
    fflush(stdout);

    while (!stop) {
        long long now = now_ms();

        /* Включаем POLLIN только тем клиентам, у которых прошла 1 секунда */
        for (nfds_t i = 1; i < nfds; i++)
            fds[i].events = (now >= next_read_ms[i]) ? POLLIN : 0;

        int ready = poll(fds, nfds, 100);
        if (ready == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            break;
        }

        /* 1. Новый клиент */
        if (fds[0].revents & POLLIN) {
            int cfd = accept(server_fd, NULL, NULL);
            if (cfd != -1) {
                if (nfds < MAX_CLIENTS + 1) {
                    fds[nfds].fd = cfd;
                    fds[nfds].events = POLLIN;
                    fds[nfds].revents = 0;
                    client_id[nfds] = next_id++;
                    next_read_ms[nfds] = now_ms();
                    printf("[SERVER] Client #%d connected (fd=%d)\n", client_id[nfds], cfd);
                    fflush(stdout);
                    nfds++;
                } else {
                    close(cfd);
                }
            }
        }

        /* 2. Читаем по 1 символу у готовых клиентов */
        now = now_ms();
        for (nfds_t i = 1; i < nfds; i++) {
            if (!(fds[i].revents & (POLLIN | POLLHUP | POLLERR)))
                continue;

            char ch;
            ssize_t n = read(fds[i].fd, &ch, 1);
            if (n > 0) {
                if (ch == '\n' || ch == '\r')
                    continue;
                next_read_ms[i] = now + 1000LL; /* пауза 1 сек для этого клиента */
                unsigned char uc = (unsigned char)ch;
                if (client_id[i] % 2 == 1) {
                    /* Клиент 1: маленькие -> peep 1, большие -> молчим */
                    if (islower(uc)) {
                        printf("peep 1\n");
                        fflush(stdout);
                    }
                } else {
                    /* Клиент 2: большие -> peep 2, маленькие -> молчим */
                    if (isupper(uc)) {
                        printf("peep 2\n");
                        fflush(stdout);
                    }
                }
            } else {
                printf("[SERVER] Client #%d disconnected\n", client_id[i]);
                fflush(stdout);
                close(fds[i].fd);
                fds[i] = fds[nfds - 1];
                client_id[i] = client_id[nfds - 1];
                next_read_ms[i] = next_read_ms[nfds - 1];
                nfds--;
                i--;
            }
        }
    }

    for (nfds_t i = 0; i < nfds; i++)
        close(fds[i].fd);
    unlink(SOCKET_PATH);
    printf("\n[SERVER] Stopped.\n");
    return 0;
}
