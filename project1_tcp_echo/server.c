#include <sys/socket.h> /* socket, bind, listen, accept */
#include <netinet/in.h> /* sockaddr_in, htons, INADDR_ANY */
#include <arpa/inet.h>  /* inet_pton, inet_ntop */
#include <sys/epoll.h>  /* epoll_create, epoll_ctl, epoll_wait */
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <signal.h>
#include "common.h"

int close_socket(int socketfd, int epollfd);

int main()
{
    signal(SIGPIPE, SIG_IGN);
    int socket_fd, epoll_fd;
    int result = 1;

    struct epoll_event epoll_registration, epoll_events[MAX_CLIENTS];

    // setup address
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;         // IPv4
    addr.sin_addr.s_addr = INADDR_ANY; // catch any address
    addr.sin_port = htons(PORT);       // on port

    socket_fd = socket(AF_INET, SOCK_STREAM, 0); // IPv4 - TCP - no flags
    if (socket_fd == -1)
    {
        printf("Cannot create socket\n");
        return -1;
    }
    int enable = 1;
    result = setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable)); // the addr can be used again after closed
    if (result == -1)
    {
        printf("Cannot setsockopt\n");
        close(socket_fd);
        return -1;
    }
    result = bind(socket_fd, (const struct sockaddr *)&addr, sizeof(addr)); // bind addr to socket
    if (result == -1)
    {
        printf("Cannot bind\n");
        close(socket_fd);
        return -1;
    }

    result = listen(socket_fd, MAX_CLIENTS);
    if (result == -1)
    {
        printf("Cannot listen to socket_fd\n");
        close(socket_fd);
        return -1;
    }

    epoll_fd = epoll_create1(0);
    if (epoll_fd == -1)
    {
        printf("Cannot create epoll fd\n");
        close(socket_fd);
        return -1;
    }
    epoll_registration.events = EPOLLIN;
    epoll_registration.data.fd = socket_fd;
    result = epoll_ctl(epoll_fd, EPOLL_CTL_ADD, socket_fd, &epoll_registration);
    if (result == -1)
    {
        printf("Cannot add socket_fd to epoll\n");
        close(socket_fd);
        return -1;
    }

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
                // int flag = fcntl(client_fd, F_GETFL, 0);
                // fcntl(client_fd, F_SETFL, flag | O_NONBLOCK);
                epoll_registration.events = EPOLLIN;
                epoll_registration.data.fd = client_fd;
                result = epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &epoll_registration);
                if (result == -1)
                {
                    printf("Failed to ADD client_fd to epoll\n");
                    continue;
                }
                printf("Connected with client %d\n", client_fd);
            }
            else
            {
                char buffer[BUFFER_SIZE];
                ssize_t n_read = recv(event_fd, buffer, sizeof(buffer), 0);
                if (n_read == 0) // peer closed connection
                {
                    close_socket(event_fd, epoll_fd);
                    continue;
                }
                if (n_read < 0) // error
                {
                    switch (errno)
                    {
                    case EAGAIN: // no data available //only occurs if NON_BLOCKING
                    case EINTR:  // interrupted by signal
                        continue;
                    default:
                        close_socket(event_fd, epoll_fd);
                        continue;
                    }
                }
                printf("%d: %.*s", event_fd, (int)n_read, buffer);
                result = 0;
                do
                {
                    result = (int)send(event_fd, buffer + result, (size_t)n_read, 0);
                    if (result == -1)
                        break;
                    n_read -= result;
                } while (n_read > 0);
                if (result == -1)
                {
                    printf("Failed to send\n");
                    continue;
                }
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
