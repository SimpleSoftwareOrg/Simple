#ifndef POSIX_NET_POSIX_NET_PAIR_H
#define POSIX_NET_POSIX_NET_PAIR_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_net/posix_net.h"

enum { PNET_PAIR_GONE = 4 };

typedef struct pnet_pair_wait_t {
    int32_t sock[2];
    uint32_t want[2];
    uint32_t ready[2];
} pnet_pair_wait_t;

typedef struct pnet_pair_sys_t {
    int64_t (*set_nonblocking)(void *ctx, int32_t sock);
    int64_t (*finish_sending)(void *ctx, int32_t sock);
    int64_t (*wait)(void *ctx, pnet_pair_wait_t *both, int32_t timeout_ms);
} pnet_pair_sys_t;

__attribute__((warn_unused_result)) int64_t pnet_resolve_v4(const char *host, pnet_addr_t *out, size_t cap, size_t *count);

extern const pnet_pair_sys_t pnet_pair_sys_libc;

#endif
