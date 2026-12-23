#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <time.h>

#include "lib/io/posix_proc/posix_proc.h"

static int64_t s_end_signals(sigset_t *mask) {
    if (sigemptyset(mask) != 0 || sigaddset(mask, SIGTERM) != 0 || sigaddset(mask, SIGINT) != 0) {
        return -(int64_t)errno;
    }
    return 0;
}

static int64_t s_block_end(void *ctx) {
    (void)ctx;
    sigset_t mask;
    int64_t made = s_end_signals(&mask);
    if (made < 0) {
        return made;
    }
    return sigprocmask(SIG_BLOCK, &mask, NULL) == 0 ? 0 : -(int64_t)errno;
}

static int64_t s_next_end(void *ctx) {
    (void)ctx;
    sigset_t mask;
    const struct timespec now = {0, 0};
    int64_t made = s_end_signals(&mask);
    if (made < 0) {
        return made;
    }
    int got = sigtimedwait(&mask, NULL, &now);
    if (got >= 0) {
        return got;
    }
    return errno == EAGAIN ? 0 : -(int64_t)errno;
}

const pproc_signals_t pproc_signals_libc = {s_block_end, s_next_end};
