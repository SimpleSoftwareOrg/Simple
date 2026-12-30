#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <unistd.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/alivebeat/alivebeat.h"

static bool send_message(const struct msghdr *message, size_t bytes) {
    int32_t descriptor = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    ssize_t sent = -1;
    if (descriptor < 0) return false;
    sent = sendmsg(descriptor, message, MSG_NOSIGNAL);
    (void)close(descriptor);
    return sent >= 0 && (size_t)sent == bytes;
}

static bool send_datagram(void *context, core_str_t place, core_str_t words) {
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    char text[ALIVEBEAT_WORDS_MOST];
    struct iovec piece = {text, words.len};
    struct msghdr message = {.msg_name = &address, .msg_iov = &piece, .msg_iovlen = 1};
    uint32_t letters = 0;
    (void)context;
    if (place.len == 0 || place.len > ALIVEBEAT_PLACE_MOST || !core_narrow_u32(place.len, &letters)) return false;
    if (words.len == 0 || words.len > ALIVEBEAT_WORDS_MOST) return false;
    memcpy(address.sun_path, place.ptr, place.len);
    if (place.ptr[0] == '@') address.sun_path[0] = '\0';
    memcpy(text, words.ptr, words.len);
    message.msg_namelen = offsetof(struct sockaddr_un, sun_path);
    message.msg_namelen += letters;
    return send_message(&message, words.len);
}

const alivebeat_port alivebeat_datagram = {NULL, send_datagram};
