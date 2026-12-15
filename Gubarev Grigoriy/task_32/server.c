/*
 * ЗАДАЧА 32 — Много клиентов через POSIX AIO (посимвольно раз в 1 сек)
 * Клиент 1 (нечётные): маленькая буква -> "peep 1", большая -> молчит.
 * Клиент 2 (чётные):   большая буква -> "peep 2", маленькая -> молчит.
 */
#define _POSIX_C_SOURCE 200809L
#include <aio.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 32

typedef struct {
    int active;
    int id;
    int fd;
    char ch;
    int aio_pending;
    long long next_read_ms;
    struct aiocb cb;
} Client;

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

static int start_read(Client *c)
{
    memset(&c->cb, 0, sizeof(c->cb));
    c->cb.aio_fildes = c->fd;
    c->cb.aio_buf = &c->ch;
    c->cb.aio_nbytes = 1; /* Solaris AIO на сокетах работает с 1 байтом */
    c->cb.aio_offset = 0;
    c->cb.aio_sigevent.sigev_notify = SIGEV_NONE;
    if (aio_read(&c->cb) == -1)
        return -1;
    c->aio_pending = 1;
    return 0;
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

    int flags = fcntl(server_fd, F_GETFL, 0);
    fcntl(server_fd, F_SETFL, flags | O_NONBLOCK);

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

    Client clients[MAX_CLIENTS];
    memset(clients, 0, sizeof(clients));
    int next_id = 1;
    struct timespec pause_ts = {0, 10000000L}; /* 10 мс */

    printf("[SERVER] AIO server on %s (1 char/sec per client, Ctrl+C to stop)...\n", SOCKET_PATH);
    fflush(stdout);

    while (!stop) {
        int did_work = 0;
        long long now = now_ms();

        /* 1. Принимаем новых клиентов */
        for (;;) {
            int cfd = accept(server_fd, NULL, NULL);
            if (cfd == -1) {
                if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
                    perror("accept");
                break;
            }
            /* На Solaris AIO требует блокирующий сокет у клиента */
            int cflags = fcntl(cfd, F_GETFL, 0);
            if (cflags != -1)
                fcntl(cfd, F_SETFL, cflags & ~O_NONBLOCK);

            int slot = -1;
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (!clients[i].active) {
                    slot = i;
                    break;
                }
            }
            if (slot == -1) {
                close(cfd);
                continue;
            }

            clients[slot].active = 1;
            clients[slot].id = next_id++;
            clients[slot].fd = cfd;
            clients[slot].aio_pending = 0;
            clients[slot].next_read_ms = now;
            if (start_read(&clients[slot]) == -1) {
                perror("aio_read");
                close(cfd);
                clients[slot].active = 0;
                continue;
            }
            did_work = 1;
            printf("[SERVER] Client #%d connected (fd=%d)\n", clients[slot].id, cfd);
            fflush(stdout);
        }

        /* 2. Проверяем заявки AIO и запускаем новые раз в 1 секунду */
        now = now_ms();
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (!clients[i].active)
                continue;

            if (!clients[i].aio_pending) {
                if (now >= clients[i].next_read_ms) {
                    if (start_read(&clients[i]) == -1) {
                        close(clients[i].fd);
                        clients[i].active = 0;
                    } else {
                        did_work = 1;
                    }
                }
                continue;
            }

            int err = aio_error(&clients[i].cb);
            if (err == EINPROGRESS || err == EAGAIN)
                continue;

            did_work = 1;
            clients[i].aio_pending = 0;

            if (err == 0) {
                ssize_t n = aio_return(&clients[i].cb);
                if (n > 0) {
                    if (clients[i].ch == '\n' || clients[i].ch == '\r') {
                        start_read(&clients[i]);
                        continue;
                    }
                    unsigned char uc = (unsigned char)clients[i].ch;
                    if (clients[i].id % 2 == 1) {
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
                    clients[i].next_read_ms = now + 1000LL; /* следующая заявка через 1 сек */
                    continue;
                }
            }

            /* Клиент отключился или ошибка */
            printf("[SERVER] Client #%d disconnected\n", clients[i].id);
            fflush(stdout);
            close(clients[i].fd);
            clients[i].active = 0;
        }

        if (!did_work)
            nanosleep(&pause_ts, NULL);
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active) {
            if (clients[i].aio_pending)
                aio_cancel(clients[i].fd, &clients[i].cb);
            close(clients[i].fd);
        }
    }
    close(server_fd);
    unlink(SOCKET_PATH);
    printf("\n[SERVER] Stopped.\n");
    return 0;
}
