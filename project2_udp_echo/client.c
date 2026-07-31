#include <stdio.h>
#include <string.h>
#include "../common.h"

int main()
{
    int socket_fd;
    struct sockaddr_in server_addr;
    char buffer[BUFFER_SIZE];
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    socklen_t addr_len = sizeof(server_addr);
    if(inet_pton(AF_INET, ADDR, &server_addr.sin_addr) != 1)
    {
        printf("Failed to convert address\n");
        return -1;
    }
   
    socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_fd == -1)
    {
        printf("Failed to create socket\n");
        return -1;
    }
    while (1)
    {
        if (!fgets(buffer, sizeof(buffer), stdin))
        {
            printf("Fgets failed\n");
            return -1;
        }
        ssize_t result = sendto(socket_fd, buffer, strlen(buffer), 0, (const struct sockaddr *)&server_addr, addr_len);
        if (result == -1)
            continue;
        result = recvfrom(socket_fd, buffer, sizeof(buffer), 0, (struct sockaddr *)&server_addr, &addr_len);
        if (result < 0)
        {
           continue; 
        }
        printf("From server: %.*s", (int)result, buffer);
    }
}
