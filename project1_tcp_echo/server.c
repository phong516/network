#include <sys/socket.h>     /* socket, bind, listen, accept */
#include <netinet/in.h>     /* sockaddr_in, htons, INADDR_ANY */
#include <arpa/inet.h>      /* inet_pton, inet_ntop */
#include <sys/epoll.h>      /* epoll_create, epoll_ctl, epoll_wait */
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include "common.h"

int close_socket(int socketfd, int epollfd);

int main()
{
    int socket_fd, epoll_fd;
    int result = 1;

    struct epoll_event epoll_registration, epoll_events[MAX_CLIENTS];

    // setup address
    struct sockaddr_in addr;
    addr.sin_family = AF_INET; // IPv4
    addr.sin_addr.s_addr = INADDR_ANY; // catch any address
    addr.sin_port = htons(PORT); // on port

    socket_fd = socket(AF_INET, SOCK_STREAM, 0); // IPv4 - TCP - no flags
    int enable = 1;
    setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable)); //the addr can be used again after closed 
    result = bind(socket_fd, (const struct sockaddr *)&addr, sizeof(addr)); //bind addr to socket
    if (result < 0)
    {
        printf("Cannot bind\n");
        close(socket_fd);
        return -1;
    }

    epoll_fd = epoll_create1(0);
    epoll_registration.events = EPOLLIN;
    epoll_registration.data.fd = socket_fd;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, socket_fd, &epoll_registration);

    listen(socket_fd, MAX_CLIENTS);

    while (1)
    {
        int n = epoll_wait(epoll_fd, epoll_events, MAX_CLIENTS, -1);
        for (int i = 0; i < n; i++)
        {
            int event_fd = epoll_events[i].data.fd;
            if (event_fd == socket_fd)
            {
                socklen_t addr_len = sizeof(addr);
                int client_fd = accept(socket_fd, (struct sockaddr *)&addr, &addr_len);
                if (client_fd < 0)
                    continue;
                //int flag = fcntl(client_fd, F_GETFL, 0);
                //fcntl(client_fd, F_SETFL, flag | O_NONBLOCK); 
                epoll_registration.events = EPOLLIN;
                epoll_registration.data.fd = client_fd;
                epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &epoll_registration);
                printf("Connected with client %d\n", client_fd);
            }
            else
            {
                char buffer[BUFFER_SIZE];
                int n_read = recv(event_fd, buffer, sizeof(buffer), MSG_DONTWAIT);
                if (n_read == 0) // peer closed connection
                {
                    close_socket(event_fd, epoll_fd);
                    continue;
                }
                if (n_read < 0) // error
                {
                    switch (errno)
                    {
                        case EAGAIN:    // no data available
                        case EINTR:     // interrupted by signal
                            continue;
                        default:
                            close_socket(event_fd, epoll_fd);
                            continue;
                    }
                }
                printf("%d: %.*s", event_fd, n_read, buffer);
                send(event_fd, buffer, n_read, 0);
            }
        }
    }

}

int close_socket(int socketfd, int epollfd)
{
    epoll_ctl(epollfd, EPOLL_CTL_DEL, socketfd, NULL);
    close(socketfd);
    printf("Disconnected client %d\n", socketfd);
    return 0;
}
