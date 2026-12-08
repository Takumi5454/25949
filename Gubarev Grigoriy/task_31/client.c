#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"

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

    printf("Connected! Type text (Ctrl+D to quit):\n");
    char line[256];
    while (fgets(line, sizeof(line), stdin) != NULL) {
        if (name) {
            char msg[300];
            int len = snprintf(msg, sizeof(msg), "[%s] %s", name, line);
            write(fd, msg, (size_t)len);
        } else {
            write(fd, line, strlen(line));
        }
    }

    close(fd);
    return 0;
}
