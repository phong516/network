#include <sys/socket.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include "common.h"

int main()
{
    signal(SIGPIPE, SIG_IGN);
    int socket_fd;
    struct pollfd poll_fd;
    int result = 1;

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    result = inet_pton(AF_INET, ADDR, &addr.sin_addr);
    if (result != 1)
    {
        printf("Failed to fill address to struct sockaddr_in\n");
        return -1;
    }

    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd == -1)
    {
        printf("Failed to create socket\n");
        return -1;
    }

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
        result = 0;
        int n_byte = (int)strlen(buffer);
        do
        {
            result = (int)send(socket_fd, buffer + result, (size_t)n_byte, 0);
            if (result == -1)
                break;
            n_byte -= result;
        } while (n_byte > 0);
        if (result == -1)
        {
            printf("Failed to send\n");
            continue;
        }

        result = poll(&poll_fd, 1, -1);
        if (result == -1)
        {
            printf("Failed to poll\n");
            continue;
        }
        if (poll_fd.revents & POLLIN)
        {
            ssize_t n_read = recv(socket_fd, buffer, sizeof(buffer), 0);
            if (n_read == 0)
            {
                printf("Connection is closed\n");
                close(socket_fd);
                return -1;
            }
            if (n_read < 0)
                switch (errno)
                {
                case EAGAIN: // no data available //only occurs if NON_BLOCKING
                case EINTR:
                    continue;
                default:
                    close(socket_fd);
                    return -1;
                }
            printf("Echo from server: %.*s", (int)n_read, buffer);
        }
    }
}