#include <errno.h>
#include <string.h>

#include "lib/io/posix_rand/posix_rand.h"

static size_t chunk_want(size_t left) { return left > PRAND_MAX_CALL ? PRAND_MAX_CALL : left; }

static int64_t read_chunk(const prand_t *r, uint8_t *buf, size_t want) {
    int64_t n = r->sys->get(r->sys_ctx, buf, want);
    if (n == -EINTR || (n >= 0 && (uint64_t)n <= want)) {
        return n;
    }
    return -EIO;
}

static bool fill_loop(const prand_t *r, uint8_t *buf, size_t len) {
    size_t got = 0;
    unsigned zeros = 0;
    while (got < len) {
        int64_t n = read_chunk(r, buf + got, chunk_want(len - got));
        if (n == -EINTR) continue;
        if (n < 0) return false;
        if (n == 0) {
            zeros++;
            if (zeros >= PRAND_MAX_ZERO_READS) return false;
            continue;
        }
        got += (size_t)n;
        zeros = 0;
    }
    return true;
}

static ports_random_err_t fill_over(const prand_t *r, void *buf, size_t len) {
    if (len == 0) {
        return PORTS_RANDOM_OK;
    }
    if (buf == NULL) {
        return PORTS_RANDOM_E_ARG;
    }
    if (fill_loop(r, buf, len)) {
        return PORTS_RANDOM_OK;
    }
    memset(buf, 0, len);
    return PORTS_RANDOM_E_FAIL;
}

static ports_random_err_t fill_real(void *ctx, void *buf, size_t len) {
    (void)ctx;
    prand_t r = {&prand_sys_libc, NULL};
    return fill_over(&r, buf, len);
}

static ports_random_err_t fill_inst(void *ctx, void *buf, size_t len) { return fill_over(ctx, buf, len); }

static const ports_random_ops_t k_real_ops = {fill_real};
static const ports_random_ops_t k_over_ops = {fill_inst};

bool prand_init(prand_t *r, const prand_sys_t *sys, void *sys_ctx) {
    if (r == NULL || sys == NULL || sys->get == NULL) {
        return false;
    }
    r->sys = sys;
    r->sys_ctx = sys_ctx;
    return true;
}

ports_random_t prand_port(void) {
    ports_random_t p = {&k_real_ops, NULL};
    return p;
}

ports_random_t prand_port_over(prand_t *r) {
    ports_random_t p = {&k_over_ops, r};
    return p;
}
