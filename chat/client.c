#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "chat_common.h"

static SOCKET sock;
static volatile LONG prompt_shown = 0;

static DWORD WINAPI recv_thread(LPVOID arg) {
    (void)arg;
    static char recv_buf[65536];
    static int recv_len = 0;

    BOOL history_done = FALSE;

    while (1) {
        int n = recv(sock, recv_buf + recv_len,
                     sizeof(recv_buf) - recv_len - 1, 0);
        if (n <= 0) {
            printf("\r*** Disconnected from server ***\n");
            ExitProcess(0);
        }
        recv_len += n;
        recv_buf[recv_len] = '\0';

        char *line = recv_buf;
        while (1) {
            char *nl = strchr(line, '\n');
            if (!nl) break;

            *nl = '\0';
            char *end = nl - 1;
            while (end >= line && (*end == '\r' || *end == '\n')) *end-- = '\0';

            if (strcmp(line, END_HISTORY_MARKER) == 0) {
                history_done = TRUE;
                printf("\rYou: ");
                fflush(stdout);
                InterlockedExchange(&prompt_shown, 1);
                line = nl + 1;
                continue;
            }

            if (history_done) {
                printf("\r%s\nYou: ", line);
                fflush(stdout);
                InterlockedExchange(&prompt_shown, 1);
            } else {
                printf("\r%s\n", line);
            }
            line = nl + 1;
        }

        recv_len -= (int)(line - recv_buf);
        if (recv_len > 0) {
            memmove(recv_buf, line, recv_len);
        }
    }
}

int main(int argc, char *argv[]) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed\n");
        return 1;
    }

    const char *host = "127.0.0.1";
    int port = PORT;

    if (argc > 1) host = argv[1];
    if (argc > 2) port = atoi(argv[2]);

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        fprintf(stderr, "socket() failed: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = inet_addr(host);
    if (addr.sin_addr.s_addr == INADDR_NONE) {
        struct hostent *he = gethostbyname(host);
        if (!he) {
            fprintf(stderr, "Could not resolve: %s\n", host);
            closesocket(sock);
            WSACleanup();
            return 1;
        }
        memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);
    }

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "connect() failed: %d\n", WSAGetLastError());
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    printf("Connected to %s:%d\n", host, port);

    char name[MAX_NAME];
    printf("Name: ");
    if (!fgets(name, sizeof(name), stdin)) {
        closesocket(sock);
        WSACleanup();
        return 1;
    }
    name[strcspn(name, "\r\n")] = '\0';
    for (int i = strlen(name) - 1; i >= 0 && name[i] == ' '; i--) name[i] = '\0';
    if (name[0] == '\0') strcpy(name, "Anonymous");

    char name_msg[MAX_NAME + 2];
    int nlen = sprintf(name_msg, "%s\n", name);
    send(sock, name_msg, nlen, 0);

    HANDLE h = CreateThread(NULL, 0, recv_thread, NULL, 0, NULL);
    if (!h) {
        fprintf(stderr, "CreateThread failed\n");
        closesocket(sock);
        WSACleanup();
        return 1;
    }
    CloseHandle(h);

    char msg[MAX_MSG + 1];
    while (1) {
        if (!InterlockedExchange(&prompt_shown, 0)) {
            printf("You: ");
            fflush(stdout);
        }
        if (!fgets(msg, sizeof(msg), stdin)) break;
        msg[strcspn(msg, "\r\n")] = '\0';
        for (int i = strlen(msg) - 1; i >= 0 && msg[i] == ' '; i--) msg[i] = '\0';
        if (msg[0] == '\0' || strcmp(msg, "/quit") == 0) break;

        char out[MAX_MSG + 2];
        int olen = sprintf(out, "%s\n", msg);
        send(sock, out, olen, 0);
    }

    closesocket(sock);
    WSACleanup();
    return 0;
}
