#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 32

static volatile sig_atomic_t stop = 0;

static void on_sigint(int sig)
{
    (void)sig;
    stop = 1;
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
    nfds_t nfds = 1;
    fds[0].fd = server_fd;
    fds[0].events = POLLIN;

    printf("[SERVER] Listening on %s (Ctrl+C to stop)...\n", SOCKET_PATH);
    fflush(stdout);

    while (!stop) {
        int ready = poll(fds, nfds, -1);
        if (ready == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            break;
        }

        /* 1. New client connection on listening socket */
        if (fds[0].revents & POLLIN) {
            int client_fd = accept(server_fd, NULL, NULL);
            if (client_fd != -1) {
                if (nfds < MAX_CLIENTS + 1) {
                    fds[nfds].fd = client_fd;
                    fds[nfds].events = POLLIN;
                    fds[nfds].revents = 0;
                    nfds++;
                    printf("[SERVER] Client connected (fd=%d). Total: %lu\n",
                           client_fd, (unsigned long)(nfds - 1));
                    fflush(stdout);
                } else {
                    close(client_fd);
                }
            }
        }

        /* 2. Data or disconnect from connected clients */
        for (nfds_t i = 1; i < nfds; i++) {
            if (!(fds[i].revents & (POLLIN | POLLHUP | POLLERR)))
                continue;

            char buf[256];
            ssize_t n = read(fds[i].fd, buf, sizeof(buf));
            if (n > 0) {
                for (ssize_t k = 0; k < n; k++)
                    buf[k] = (char)toupper((unsigned char)buf[k]);
                write(STDOUT_FILENO, buf, (size_t)n);
            } else {
                printf("[SERVER] Client disconnected (fd=%d). Left: %lu\n",
                       fds[i].fd, (unsigned long)(nfds - 2));
                fflush(stdout);
                close(fds[i].fd);
                fds[i] = fds[nfds - 1]; /* replace removed slot with the last one */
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
