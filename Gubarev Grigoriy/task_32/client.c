#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"

int main(int argc, char **argv)
{
    const char *name = (argc >= 2) ? argv[1] : "Client";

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

    const char *lines[] = {
        "Hello from AIO client!",
        "This is a test message.",
        "Asynchronous IO works!"
    };

    for (size_t i = 0; i < 3; i++) {
        char msg[256];
        int len = snprintf(msg, sizeof(msg), "[%s] %s\n", name, lines[i]);
        printf("[CLIENT %s] Sending: %s", name, msg);
        write(fd, msg, (size_t)len);
        sleep(1);
    }

    close(fd);
    return 0;
}
