#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"

int main(void)
{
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

    const char *messages[] = {
        "Hello World!\n",
        "This is a Test Message.\n",
        "Unix domain sockets work!\n"
    };

    for (size_t i = 0; i < 3; i++) {
        printf("[CLIENT] Sending: %s", messages[i]);
        write(fd, messages[i], strlen(messages[i]));
    }

    close(fd);
    return 0;
}
