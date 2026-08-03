
#include "../common.h"
#include <sys/epoll.h>
#include <pthread.h>
#include <string.h>
#include <fcntl.h>

#define SLOTS MAX_CLIENTS
#define WORKERS 2

enum connection_state
{
    CONNECTION_FREE,
    CONNECTION_PARSING,
    CONNECTION_HANDLING
};

enum worker_state
{
    WORKER_FREE,
    WORKER_BUSY
};

struct connection
{
    enum connection_state state;
    int fd;
    char rx_buffer[BUFFER_SIZE + 1];
    size_t buffer_len;
};

struct worker
{
    enum worker_state state;
    pthread_t thread;
};

struct job
{
    int fd;
    char path[BUFFER_SIZE];
};

struct job_queue
{
    struct job jobs[SLOTS];
    int head, count;
    pthread_mutex_t mutex;
    pthread_cond_t not_full_cond, not_empty_cond;
};

enum parse_result
{
    PARSE_INCOMPLETE,
    PARSE_VALID,
    PARSE_INVALID
};

void reset_connection(struct connection *conn);
void reset_all_connections(struct connection *connections);
int get_free_slot(struct connection *connections);
int close_connection(struct connection *connection, int epoll_fd);
void set_connection(struct connection *connection, const struct connection other_connection);
enum connection_state get_fd_state(const struct connection *connections, int fd);
int get_fd_connection(const struct connection *connections, int fd);
enum parse_result parse_request(const struct connection *connection, struct job *job);
void job_queue_init(struct job_queue *queueu);
void job_queue_push(struct job_queue *queue, struct job job);
struct job job_queue_pop(struct job_queue *queue);
void *worker_thread(void *arg);
void handle_job(const struct job *job);

int main()
{
    signal(SIGPIPE, SIG_IGN);

    struct connection connections[SLOTS];
    reset_all_connections(connections);

    pthread_t workers[WORKERS];

    struct job_queue queue;
    job_queue_init(&queue);
    for (int i = 0; i < WORKERS; i++)
    {
        pthread_create(&workers[i], NULL, worker_thread, &queue);
    }

    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (socket_fd < 0)
    {
        printf("Failed go create socket\n");
        return -1;
    }
    struct sockaddr_in addr = {
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_family = AF_INET,
        .sin_port = htons(PORT)};
    socklen_t addr_len = sizeof(addr);
    if (bind(socket_fd, (const struct sockaddr *)&addr, addr_len) == -1)
    {
        printf("Failed to bind\n");
        return -1;
    }
    if (listen(socket_fd, MAX_CLIENTS) == -1)
    {
        printf("Failed to listen\n");
        return -1;
    }

    int epoll_fd = epoll_create1(0);
    if (epoll_fd == -1)
    {
        printf("Failed to create epoll\n");
        return -1;
    }

    struct epoll_event epoll_registration, epoll_events[MAX_CLIENTS];
    epoll_registration.events = EPOLLIN;
    epoll_registration.data.fd = socket_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, socket_fd, &epoll_registration) == -1)
    {
        printf("Failed to ADD EPOLL CTL\n");
        return -1;
    }
    while (1)
    {
        int n = epoll_wait(epoll_fd, epoll_events, MAX_CLIENTS, -1);
        if (n == -1)
            continue;
        for (int i = 0; i < n; i++)
        {
            int event_fd = epoll_events[i].data.fd;
            if (event_fd == socket_fd)
            {
                int client_fd = accept(socket_fd, (struct sockaddr *)&addr, &addr_len);
                if (client_fd == -1)
                {
                    printf("Cannot accept new connection\n");
                    continue;
                }
                int flags = fcntl(client_fd, F_GETFL, 0);
                fcntl(client_fd, F_SETFL, flags | O_NONBLOCK);
                epoll_registration.data.fd = client_fd;
                epoll_registration.events = EPOLLIN;
                if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &epoll_registration) == -1)
                {
                    printf("Failed to add fd %d to epoll\n", client_fd);
                    continue;
                }

                int free_slot = get_free_slot(connections);
                if (free_slot == -1)
                {
                    printf("No free slot for new connection\n");
                    close(client_fd);
                    continue;
                }
                set_connection(&connections[free_slot], (struct connection){.state = CONNECTION_PARSING, .fd = client_fd, .buffer_len = 0});
                printf("Connected with client %d\n", client_fd);
            }
            else
            {
                if (get_fd_state(connections, event_fd) == CONNECTION_HANDLING)
                    continue;
                int connection_index = get_fd_connection(connections, event_fd);
                if (connection_index == -1)
                    continue;
                struct connection *connection = &connections[connection_index];
                char *rx_buffer = connection->rx_buffer;
                size_t *buffer_len = &connection->buffer_len;
                if (*buffer_len >= BUFFER_SIZE)
                {
                    close_connection(connection, epoll_fd);
                    printf("Client %d sent too much data\n", event_fd);
                }
                ssize_t bytes_received = recv(event_fd, rx_buffer + *buffer_len, BUFFER_SIZE - *buffer_len, 0);
                if (bytes_received == 0)
                {
                    close_connection(connection, epoll_fd);
                    reset_connection(connection);
                    printf("Client %d disconnected\n", event_fd);
                }
                if (bytes_received < 0)
                {
                    if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
                        continue;
                    close_connection(connection, epoll_fd);
                    reset_connection(connection);
                    printf("Client %d disconnected\n", event_fd);
                }
                *buffer_len += (size_t)bytes_received;
                rx_buffer[*buffer_len] = '\0';
                struct job job = {.fd = -1, .path = ""};
                switch (parse_request(connection, &job))
                {
                case PARSE_INCOMPLETE:
                    break;
                case PARSE_INVALID:
                    close_connection(connection, epoll_fd);
                    printf("Client %d sent invalid request\n", event_fd);
                    break;
                case PARSE_VALID:
                    set_connection(connection, (struct connection){.state = CONNECTION_HANDLING, .fd = event_fd, .buffer_len = *buffer_len});
                    job_queue_push(&queue, job);
                    break;
                }
            }
        }
    }

    return 0;
}

void reset_connection(struct connection *conn)
{
    conn->state = CONNECTION_FREE;
    conn->fd = -1;
    conn->buffer_len = 0;
}

void reset_all_connections(struct connection *connections)
{
    for (int i = 0; i < SLOTS; i++)
    {
        reset_connection(&connections[i]);
    }
}

int get_free_slot(struct connection *connections)
{
    for (int i = 0; i < SLOTS; i++)
    {
        if (connections[i].state == CONNECTION_FREE)
            return i;
    }
    return -1;
}

int close_connection(struct connection *connection, int epoll_fd)
{
    int result = 0;
    if (connection->fd != -1)
    {
        result = epoll_ctl(epoll_fd, EPOLL_CTL_DEL, connection->fd, NULL);
        result |= close(connection->fd);
        reset_connection(connection);
    }
    return result;
}

void set_connection(struct connection *connection, const struct connection other_connection)
{
    connection->state = other_connection.state;
    connection->fd = other_connection.fd;
    connection->buffer_len = other_connection.buffer_len;
}

enum connection_state get_fd_state(const struct connection *connections, int fd)
{
    for (int i = 0; i < SLOTS; i++)
    {
        if (connections[i].fd == fd)
            return connections[i].state;
    }
    return CONNECTION_FREE;
}

int get_fd_connection(const struct connection *connections, int fd)
{
    for (int i = 0; i < SLOTS; i++)
    {
        if (connections[i].fd == fd)
            return i;
    }
    return -1;
}

enum parse_result parse_request(const struct connection *connection, struct job *job)
{
    const char *buffer = connection->rx_buffer;
    char *header_end = strstr(buffer, "\r\n\r\n");
    if (header_end == NULL)
        return PARSE_INCOMPLETE;
    char *line_end = strstr(buffer, "\r\n");
    if (line_end == header_end)
        return PARSE_INVALID;
    char method[16];
    char uri[BUFFER_SIZE];
    char version[16];
    if (sscanf(buffer, "%15s %1023s %15s", method, uri, version) != 3)
        return PARSE_INVALID;
    if (strcmp(method, "GET") != 0)
        return PARSE_INVALID;
    size_t request_len = (size_t)(line_end - buffer);
    memcpy(job->path, uri, request_len);
    job->path[request_len] = '\0';
    job->fd = connection->fd;
    return PARSE_VALID;
}

void job_queue_init(struct job_queue *queue)
{
    queue->head = 0;
    queue->count = 0;
    pthread_mutex_init(&queue->mutex, NULL);
    pthread_cond_init(&queue->not_full_cond, NULL);
    pthread_cond_init(&queue->not_empty_cond, NULL);
}

void job_queue_push(struct job_queue *queue, struct job job)
{
    pthread_mutex_lock(&queue->mutex);
    while (queue->count == SLOTS)
        pthread_cond_wait(&queue->not_full_cond, &queue->mutex);
    queue->jobs[(queue->head + queue->count) % SLOTS] = job;
    queue->count++;
    pthread_cond_signal(&queue->not_empty_cond);
    pthread_mutex_unlock(&queue->mutex);
}

struct job job_queue_pop(struct job_queue *queue)
{
    pthread_mutex_lock(&queue->mutex);
    while (queue->count == 0)
        pthread_cond_wait(&queue->not_empty_cond, &queue->mutex);
    struct job job = queue->jobs[queue->head];
    queue->head = (queue->head + 1) % SLOTS;
    queue->count--;
    pthread_cond_signal(&queue->not_full_cond);
    pthread_mutex_unlock(&queue->mutex);
    return job;
}

void *worker_thread(void *arg)
{
    struct job_queue *queue = arg;
    while (1)
    {
        struct job job = job_queue_pop(queue);
        handle_job(&job);
    }
}

void handle_job(const struct job *job)
{
    int fd = job->fd;
    char body[128];
    snprintf(body, sizeof(body), "HELLO WORLD %d", fd);
    size_t body_len = strlen(body); // 11 bytes

    // Format the HTTP response headers and body
    char response[256];
    int response_len = snprintf(
        response, sizeof(response),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/plain\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        (int)body_len,
        body);
    ssize_t total_bytes_sent = 0;
    do
    {
        ssize_t bytes_sent = send(fd, response + total_bytes_sent, (size_t)response_len, 0);
        if (bytes_sent <= 0)
            break;
        total_bytes_sent += bytes_sent;
        response_len -= (int)bytes_sent;
    } while (response_len > 0);
}
