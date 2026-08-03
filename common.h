#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>

#define MAX_CLIENTS 10
#define PORT 8080
#define ADDR "127.0.0.1"
#define BUFFER_SIZE 1024