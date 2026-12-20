#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "lib/io/qmp/qmp_io.h"

static int32_t neg_errno_i32(void) {
    return errno != 0 ? -(int32_t)errno : -(int32_t)EIO;
}

static int64_t neg_errno(void) {
    return errno != 0 ? -(int64_t)errno : -(int64_t)EIO;
}

static int32_t sys_socket(void *context) {
    (void)context;
    int32_t desc = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return desc < 0 ? neg_errno_i32() : desc;
}

static int64_t sys_connect(void *context, int32_t descriptor, const char *socket_path) {
    struct sockaddr_un addr;
    size_t len = strlen(socket_path);
    (void)context;
    if (len == 0u || len >= sizeof addr.sun_path) {
        return -(int64_t)EINVAL;
    }
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, socket_path, len + 1u);
    int32_t status = connect(descriptor, &addr, sizeof addr);
    return status == 0 ? 0 : neg_errno();
}

static int64_t sys_poll_out(void *context, int32_t descriptor) {
    struct pollfd entry = {descriptor, POLLOUT, 0};
    (void)context;
    int32_t status = poll(&entry, 1u, 0);
    return status < 0 ? neg_errno() : (int64_t)status;
}

static int64_t sys_so_error(void *context, int32_t descriptor) {
    int32_t err = 0;
    socklen_t len = sizeof err;
    (void)context;
    if (getsockopt(descriptor, SOL_SOCKET, SO_ERROR, &err, &len) != 0) {
        return neg_errno();
    }
    return err;
}

static int64_t sys_send(void *context, int32_t descriptor, const void *buf, size_t len) {
    (void)context;
    ssize_t wrote = send(descriptor, buf, len, MSG_NOSIGNAL);
    return wrote < 0 ? neg_errno() : (int64_t)wrote;
}

static int64_t sys_recv(void *context, int32_t descriptor, void *buf, size_t cap) {
    (void)context;
    ssize_t got = recv(descriptor, buf, cap, 0);
    return got < 0 ? neg_errno() : (int64_t)got;
}

static int64_t sys_close(void *context, int32_t descriptor) {
    (void)context;
    return close(descriptor) == 0 ? 0 : neg_errno();
}

const qmp_sys qmp_sys_libc = {
    sys_socket, sys_connect, sys_poll_out, sys_so_error, sys_send, sys_recv, sys_close};
