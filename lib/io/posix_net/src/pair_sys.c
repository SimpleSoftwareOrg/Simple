#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stddef.h>
#include <sys/socket.h>

#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/posix_net_pair.h"

static int64_t pair_error(void) { return errno != 0 ? -(int64_t)errno : -(int64_t)EIO; }

static int64_t pair_set_nonblocking(void *ctx, int32_t sock) {
    (void)ctx;
    int flags = fcntl(sock, F_GETFL);
    if (flags < 0) {
        return pair_error();
    }
    return fcntl(sock, F_SETFL, flags | O_NONBLOCK) == 0 ? 0 : pair_error();
}

static int64_t pair_finish_sending(void *ctx, int32_t sock) {
    (void)ctx;
    return shutdown(sock, SHUT_WR) == 0 ? 0 : pair_error();
}

enum { PAIR_WANTS = PNET_POLL_IN | PNET_POLL_OUT | PNET_PAIR_GONE };

static struct pollfd pair_entry(int32_t sock, uint32_t want) {
    static const short events[4] = {0, POLLIN, POLLOUT, POLLIN | POLLOUT};
    struct pollfd entry = {want == 0u ? -1 : sock, events[want & (PNET_POLL_IN | PNET_POLL_OUT)], 0};
    return entry;
}

static uint32_t pair_ready(const struct pollfd *entry, uint32_t want) {
    if ((entry->revents & (POLLERR | POLLHUP)) != 0) {
        return want;
    }
    uint32_t ready = (entry->revents & POLLIN) != 0 ? PNET_POLL_IN : 0u;
    return ready | ((entry->revents & POLLOUT) != 0 ? PNET_POLL_OUT : 0u);
}

static int64_t pair_wait(void *ctx, pnet_pair_wait_t *both, int32_t timeout_ms) {
    (void)ctx;
    if (both == NULL || (both->want[0] | both->want[1]) > (uint32_t)PAIR_WANTS) {
        return -(int64_t)EINVAL;
    }
    struct pollfd entries[2] = {pair_entry(both->sock[0], both->want[0]), pair_entry(both->sock[1], both->want[1])};
    both->ready[0] = 0u;
    both->ready[1] = 0u;
    int count = poll(entries, sizeof entries / sizeof entries[0], timeout_ms < 0 ? -1 : timeout_ms);
    if (count < 0) {
        return pair_error();
    }
    if (((entries[0].revents | entries[1].revents) & POLLNVAL) != 0) {
        return -(int64_t)EBADF;
    }
    both->ready[0] = pair_ready(&entries[0], both->want[0]);
    both->ready[1] = pair_ready(&entries[1], both->want[1]);
    return count;
}

const pnet_pair_sys_t pnet_pair_sys_libc = {pair_set_nonblocking, pair_finish_sending, pair_wait};
