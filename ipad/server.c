#include "server.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0 // en iOS se usa SO_NOSIGPIPE
#endif

enum { BUFFER = 256 * 1024, TIMEOUT_MS = 3000 };

static SphCallbacks cb;
static pthread_t thread;
static int running, udp = -1, listener = -1, wake[2] = {-1, -1};
static int client = -1;
static pthread_mutex_t clientLock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t buffer[BUFFER];

static long long now_ms(void)
{
    struct timeval t;
    gettimeofday(&t, NULL);
    return (long long) t.tv_sec * 1000 + t.tv_usec / 1000;
}

static int open_port(int type)
{
    int fd = socket(AF_INET, type, 0), one = 1;
    if (fd < 0)
        return -1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(SPH_PORT);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *) &a, sizeof a) || (type == SOCK_STREAM && listen(fd, 4))) {
        close(fd);
        return -1;
    }
    fcntl(fd, F_SETFL, O_NONBLOCK);
    return fd;
}

static int send_all(int fd, const uint8_t *p, size_t n)
{
    while (n) {
        ssize_t k = send(fd, p, n, MSG_NOSIGNAL);
        if (k <= 0) {
            if (k < 0 && errno == EINTR)
                continue;
            return -1;
        }
        p += k;
        n -= (size_t) k;
    }
    return 0;
}

static int send_message(int fd, char type, const char *data, size_t size)
{
    uint8_t head[5] = {(uint8_t) (size + 1), (uint8_t) ((size + 1) >> 8),
                       (uint8_t) ((size + 1) >> 16), (uint8_t) ((size + 1) >> 24), (uint8_t) type};
    return send_all(fd, head, 5) || send_all(fd, (const uint8_t *) data, size);
}

void sph_send_command(const char *json, size_t size)
{
    pthread_mutex_lock(&clientLock);
    if (client >= 0 && size < 65536 && send_message(client, 'C', json, size))
        shutdown(client, SHUT_RDWR); // el hilo de red lo verá y cerrará
    pthread_mutex_unlock(&clientLock);
}

static void drop_client(void)
{
    pthread_mutex_lock(&clientLock);
    const int had = client >= 0;
    if (had)
        close(client);
    client = -1;
    pthread_mutex_unlock(&clientLock);
    if (had)
        cb.connection(cb.context, NULL);
}

static void accept_client(void)
{
    struct sockaddr_in from;
    socklen_t len = sizeof from;
    int fd = accept(listener, (struct sockaddr *) &from, &len), one = 1;
    if (fd < 0)
        return;
    fcntl(fd, F_SETFL, 0);
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
#ifdef SO_NOSIGPIPE
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    struct timeval limit = {1, 0}; // que un PC colgado no congele la interfaz
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit);

    if (client >= 0) { // una pista a la vez; la otra reintenta sola
        send_message(fd, 'B', "", 0);
        shutdown(fd, SHUT_WR);
        close(fd);
        return;
    }
    pthread_mutex_lock(&clientLock);
    client = fd;
    pthread_mutex_unlock(&clientLock);
    char ip[INET_ADDRSTRLEN] = "";
    inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
    cb.connection(cb.context, ip);
}

static void answer_discovery(void)
{
    char q[16];
    struct sockaddr_in from;
    socklen_t len = sizeof from;
    ssize_t n = recvfrom(udp, q, sizeof q, 0, (struct sockaddr *) &from, &len);
    if (n == 5 && !memcmp(q, "SPHA?", 5))
        sendto(udp, "SPHA!", 5, 0, (struct sockaddr *) &from, len);
}

static void *loop(void *unused)
{
    size_t used = 0;
    long long last = 0;
    (void) unused;

    for (;;) {
        struct pollfd p[4] = {
            {wake[0], POLLIN, 0}, {udp, POLLIN, 0}, {listener, POLLIN, 0}, {client, POLLIN, 0}};
        if (poll(p, client >= 0 ? 4 : 3, 500) < 0 && errno != EINTR)
            break;
        if (p[0].revents)
            break;
        if (p[1].revents)
            answer_discovery();
        if (p[2].revents) {
            const int before = client;
            accept_client();
            if (before < 0) {
                used = 0;
                last = now_ms();
                continue;
            }
        }
        if (client < 0)
            continue;
        if (p[3].revents) {
            ssize_t n = recv(client, buffer + used, BUFFER - used, 0);
            if (n <= 0) {
                drop_client();
                continue;
            }
            used += (size_t) n;
            last = now_ms();

            size_t at = 0;
            int bad = 0;
            while (used - at >= 5) {
                const uint8_t *m = buffer + at;
                const uint32_t size = m[0] | m[1] << 8 | m[2] << 16 | (uint32_t) m[3] << 24;
                if (size < 1 || size > BUFFER - 4) {
                    bad = 1;
                    break;
                }
                if (used - at < 4 + (size_t) size)
                    break;
                cb.message(cb.context, (char) m[4], m + 5, size - 1);
                at += 4 + (size_t) size;
            }
            if (bad) {
                drop_client();
                continue;
            }
            memmove(buffer, buffer + at, used - at);
            used -= at;
        } else if (now_ms() - last > TIMEOUT_MS)
            drop_client(); // PC suspendido o fuera de la red
    }
    drop_client();
    return NULL;
}

static void close_all(void)
{
    int *all[] = {&udp, &listener, &wake[0], &wake[1]};
    for (int i = 0; i < 4; i++) {
        if (*all[i] >= 0)
            close(*all[i]);
        *all[i] = -1;
    }
}

int sph_start(SphCallbacks callbacks)
{
    if (running)
        return 0;
    cb = callbacks;
    udp = open_port(SOCK_DGRAM);
    listener = open_port(SOCK_STREAM);
    if (udp < 0 || listener < 0 || pipe(wake) || pthread_create(&thread, NULL, loop, NULL)) {
        close_all();
        return -1;
    }
    running = 1;
    return 0;
}

void sph_stop(void)
{
    if (!running)
        return;
    running = 0;
    if (write(wake[1], "x", 1) < 0) {}
    pthread_join(thread, NULL);
    close_all();
}
