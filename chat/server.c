#define FD_SETSIZE 1025
#define WIN32_LEAN_AND_MEAN

#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "chat_common.h"

typedef struct {
    SOCKET fd;
    char name[MAX_NAME];
    BOOL active;
} Client;

static Client clients[MAX_CLIENTS];
static char history[MAX_HISTORY][MAX_MSG + MAX_NAME + 32];
static int history_count;
static int history_next;

static void send_all(const char *msg, SOCKET exclude) {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].fd != exclude) {
            send(clients[i].fd, msg, (int)strlen(msg), 0);
        }
    }
}

static int find_slot(void) {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!clients[i].active) return i;
    }
    return -1;
}

static void add_history(const char *msg) {
    strcpy(history[history_next], msg);
    history_next = (history_next + 1) % MAX_HISTORY;
    if (history_count < MAX_HISTORY) history_count++;
}

static void send_history(SOCKET sock) {
    int oldest = (history_next - history_count + MAX_HISTORY) % MAX_HISTORY;
    for (int i = 0; i < history_count; i++) {
        const char *h = history[(oldest + i) % MAX_HISTORY];
        send(sock, h, (int)strlen(h), 0);
    }
    send(sock, END_HISTORY_MARKER "\n", (int)strlen(END_HISTORY_MARKER) + 1, 0);
}

int main(void) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed\n");
        return 1;
    }

    SOCKET server = socket(AF_INET, SOCK_STREAM, 0);
    if (server == INVALID_SOCKET) {
        fprintf(stderr, "socket() failed: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "bind() failed: %d\n", WSAGetLastError());
        closesocket(server);
        WSACleanup();
        return 1;
    }

    if (listen(server, SOMAXCONN) == SOCKET_ERROR) {
        fprintf(stderr, "listen() failed: %d\n", WSAGetLastError());
        closesocket(server);
        WSACleanup();
        return 1;
    }

    printf("Chat server listening on port %d...\n", PORT);

    history_count = 0;
    history_next = 0;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].active = FALSE;
    }

    while (1) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server, &readfds);

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].active) {
                FD_SET(clients[i].fd, &readfds);
            }
        }

        if (select(0, &readfds, NULL, NULL, NULL) == SOCKET_ERROR) {
            fprintf(stderr, "select() failed: %d\n", WSAGetLastError());
            break;
        }

        if (FD_ISSET(server, &readfds)) {
            struct sockaddr_in client_addr;
            int addrlen = sizeof(client_addr);
            SOCKET new_fd = accept(server, (struct sockaddr *)&client_addr, &addrlen);
            if (new_fd != INVALID_SOCKET) {
                int slot = find_slot();
                if (slot == -1) {
                    const char *err = "*** Server full, try again later\n";
                    send(new_fd, err, (int)strlen(err), 0);
                    closesocket(new_fd);
                } else {
                    clients[slot].fd = new_fd;
                    clients[slot].active = TRUE;
                    clients[slot].name[0] = '\0';
                }
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (!clients[i].active) continue;
            if (!FD_ISSET(clients[i].fd, &readfds)) continue;

            char buf[MAX_MSG + 1];
            int n = recv(clients[i].fd, buf, MAX_MSG, 0);
            if (n <= 0) {
                if (clients[i].name[0] != '\0') {
                    char leave_msg[MAX_NAME + 32];
                    sprintf(leave_msg, "*** %s has left\n", clients[i].name);
                    send_all(leave_msg, INVALID_SOCKET);
                    add_history(leave_msg);
                    printf("%s", leave_msg);
                }
                clients[i].active = FALSE;
                closesocket(clients[i].fd);
                continue;
            }

            buf[n] = '\0';
            while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' || buf[n - 1] == ' ')) {
                buf[--n] = '\0';
            }
            if (n == 0) continue;

            if (clients[i].name[0] == '\0') {
                snprintf(clients[i].name, MAX_NAME, "%s", buf);

                send_history(clients[i].fd);

                char join_msg[MAX_NAME + 32];
                sprintf(join_msg, "*** %s has joined\n", clients[i].name);
                send_all(join_msg, clients[i].fd);
                add_history(join_msg);
                printf("%s", join_msg);
            } else {
                char out[MAX_MSG + MAX_NAME + 32];
                sprintf(out, "%s: %s\n", clients[i].name, buf);
                send_all(out, clients[i].fd);
                add_history(out);
                printf("%s", out);
            }
        }
    }

    closesocket(server);
    WSACleanup();
    return 0;
}
