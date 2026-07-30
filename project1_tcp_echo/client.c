#include <sys/socket.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <arpa/inet.h>
#include <errno.h>
#include "common.h"

int main()
{
    int socket_fd;
    struct pollfd poll_fd;
    int result = 1;

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, ADDR, &addr.sin_addr);

    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    int enable = 1;
    setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));

    result = connect(socket_fd, (const struct sockaddr *)&addr, (socklen_t)sizeof(addr));
    if (result < 0)
    {
        printf("Cannot connect\n");
        close(socket_fd);
        return -1;
    }
    poll_fd.events = POLLIN;
    poll_fd.fd = socket_fd;
    while (1)
    {
        char buffer[BUFFER_SIZE];
        if (!fgets(buffer, sizeof(buffer), stdin))
        {
            close(socket_fd);
            return -1;
        }
        send(socket_fd, buffer, strlen(buffer), 0);

        poll(&poll_fd, 1, -1);
        if (poll_fd.revents & POLLIN)
        {
            int n_read = recv(socket_fd, buffer, sizeof(buffer), 0);
            if (n_read == 0)
            {
                printf("Connection is closed\n");
                close(socket_fd);
                return -1;
            }
            if (n_read < 0)
            switch (errno)
            {
                case EAGAIN:
                case EINTR:
                    continue;
                default:
                    close(socket_fd);
                    return -1;
            }
            printf("Echo from server: %.*s", n_read, buffer);
        }
    }
}