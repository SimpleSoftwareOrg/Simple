#include "tools/nodelab/wiresock.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

enum { WIRE_BACKLOG = 32, WIRE_KIND = SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC };

static int32_t good_or_closed(int32_t descriptor, int32_t result) {
    if (result == 0) return descriptor;
    (void)close(descriptor);
    return -1;
}

int32_t wiresock_listen(const char *address, uint16_t port) {
    struct sockaddr_in place = {.sin_family = AF_INET, .sin_port = htons(port)};
    int32_t again = 1;
    int32_t listener;
    if (inet_pton(AF_INET, address, &place.sin_addr) != 1) return -1;
    listener = socket(AF_INET, WIRE_KIND, 0);
    if (listener < 0) return -1;
    (void)setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &again, sizeof again);
    if (bind(listener, (const struct sockaddr *)&place, sizeof place) != 0) return good_or_closed(listener, -1);
    return good_or_closed(listener, listen(listener, WIRE_BACKLOG));
}

uint16_t wiresock_port(int32_t listener) {
    struct sockaddr_in place = {.sin_family = AF_INET};
    socklen_t len = sizeof place;
    return getsockname(listener, (struct sockaddr *)&place, &len) == 0 ? ntohs(place.sin_port) : 0;
}

int32_t wiresock_accept(int32_t listener, uint32_t *node) {
    struct sockaddr_in place = {.sin_family = AF_INET};
    socklen_t len = sizeof place;
    int32_t at_once = 1;
    int32_t caller = accept(listener, (struct sockaddr *)&place, &len);
    if (caller < 0) return -1;
    (void)setsockopt(caller, IPPROTO_TCP, TCP_NODELAY, &at_once, sizeof at_once);
    *node = ntohl(place.sin_addr.s_addr) & 0xffu;
    return good_or_closed(caller, fcntl(caller, F_SETFL, O_NONBLOCK));
}

void wiresock_finish(int32_t caller) {
    (void)shutdown(caller, SHUT_WR);
}
