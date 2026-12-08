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
    int fd;
    char ch;
    struct aiocb cb;
} Client;

static volatile sig_atomic_t stop = 0;

static void on_sigint(int sig)
{
    (void)sig;
    stop = 1;
}

static int start_read(Client *c)
{
    memset(&c->cb, 0, sizeof(c->cb));
    c->cb.aio_fildes = c->fd;
    c->cb.aio_buf = &c->ch;
    c->cb.aio_nbytes = 1; /* Solaris AIO on sockets works reliably with 1 byte */
    c->cb.aio_offset = 0;
    c->cb.aio_sigevent.sigev_notify = SIGEV_NONE;
    return aio_read(&c->cb);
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

    /* Non-blocking listen socket so accept() does not block the AIO loop */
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
    int active_count = 0;

    printf("[SERVER] AIO server listening on %s (Ctrl+C to stop)...\n", SOCKET_PATH);
    fflush(stdout);

    struct timespec pause_ts = {0, 10000000L}; /* 10 ms */

    while (!stop) {
        int did_work = 0;

        /* 1. Accept any new clients */
        for (;;) {
            int cfd = accept(server_fd, NULL, NULL);
            if (cfd == -1) {
                if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
                    perror("accept");
                break;
            }
            /* Solaris AIO requires blocking client sockets */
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
            clients[slot].fd = cfd;
            if (start_read(&clients[slot]) == -1) {
                perror("aio_read");
                close(cfd);
                clients[slot].active = 0;
                continue;
            }
            active_count++;
            did_work = 1;
            printf("[SERVER] Client connected (fd=%d). Total: %d\n", cfd, active_count);
            fflush(stdout);
        }

        /* 2. Check completed AIO read requests */
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (!clients[i].active)
                continue;

            int err = aio_error(&clients[i].cb);
            if (err == EINPROGRESS || err == EAGAIN)
                continue;

            did_work = 1;
            if (err == 0) {
                ssize_t n = aio_return(&clients[i].cb);
                if (n > 0) {
                    char upper = (char)toupper((unsigned char)clients[i].ch);
                    write(STDOUT_FILENO, &upper, 1);
                    if (start_read(&clients[i]) == 0)
                        continue;
                }
            }

            /* EOF or error: disconnect client */
            int fd = clients[i].fd;
            close(fd);
            clients[i].active = 0;
            active_count--;
            printf("[SERVER] Client disconnected (fd=%d). Left: %d\n", fd, active_count);
            fflush(stdout);
        }

        if (!did_work)
            nanosleep(&pause_ts, NULL);
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active) {
            aio_cancel(clients[i].fd, &clients[i].cb);
            close(clients[i].fd);
        }
    }
    close(server_fd);
    unlink(SOCKET_PATH);
    printf("\n[SERVER] Stopped.\n");
    return 0;
}
