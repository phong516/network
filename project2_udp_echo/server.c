#include "../common.h"
#include <stdio.h>

int main()
{
    signal(SIGPIPE, SIG_IGN);
    int socket_fd;
    int result;
    char buffer[BUFFER_SIZE];
    struct sockaddr_in server_addr, client_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;
    socklen_t addr_len = sizeof(client_addr);
    socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_fd == -1)
    {
        printf("Cannot create socket\n");
        return -1;
    }
    result = bind(socket_fd, (const struct sockaddr *)&server_addr, sizeof(server_addr));
    if (result == -1)
    {
        printf("Failed to bind\n");
        close(socket_fd);
        return -1;
    }

    while (1)
    {
        ssize_t n = recvfrom(socket_fd, buffer, sizeof(buffer), 0, (struct sockaddr *)&client_addr, &addr_len);
        if (n < 0)
            continue;
        printf("Client %s: %.*s", inet_ntoa(client_addr.sin_addr), (int)n, buffer);
        result = (int)sendto(socket_fd, buffer, (size_t)n, 0, (const struct sockaddr *)&client_addr, addr_len);
        if (result < 0)
        {
            continue;
        }
    }
    return 0;
}