#include <sys/socket.h>     /* socket, bind, listen, accept */
#include <netinet/in.h>     /* sockaddr_in, htons, INADDR_ANY */
#include <arpa/inet.h>      /* inet_pton, inet_ntop */
#include <sys/epoll.h>      /* epoll_create, epoll_ctl, epoll_wait */
#include <fcntl.h>
#include <string.h>

#define PORT 8080
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

int main()
{
    int socket_fd, epoll_fd;

    struct epoll_event epoll_registration, epoll_events[MAX_CLIENTS];

    // setup address
    struct sockaddr_in addr;
    addr.sin_family = AF_INET; // IPv4
    addr.sin_addr.s_addr = INADDR_ANY; // catch any address
    addr.sin_port = htons(8080); // on port

    socket_fd = socket(AF_INET, SOCK_STREAM, 0); // IPv4 - TCP - no flags
    int enable = 1;
    setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable)); //the addr can be used again after closed 
    bind(socket_fd, (const struct sockaddr *)&addr, sizeof(addr)); //bind addr to socket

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
            if (epoll_events[i].data.fd == socket_fd)
            {
                int addr_len = sizeof(addr);
                int client_fd = accept(socket_fd, (struct sockaddr *)&addr, &addr_len);
                //int flag = fcntl(client_fd, F_GETFL, 0);
                //fcntl(client_fd, F_SETFL, flag | O_NONBLOCK); 
                epoll_registration.events = EPOLLIN;
                epoll_registration.data.fd = client_fd;
                epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &epoll_registration);
            }
            else
            {
                char buffer[BUFFER_SIZE];
                int n_read = recv(epoll_events[i].data.fd, buffer, sizeof(buffer), MSG_DONTWAIT);
                if (n_read < 0)
                    continue;
                send(epoll_events[i].data.fd, buffer, strlen(buffer), 0);
            }
        }
    }

}