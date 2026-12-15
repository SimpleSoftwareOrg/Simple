#include <stddef.h>
#include <string.h>

#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const unsigned char *held_blob;
static uint32_t held_blob_bytes;
static unsigned char held_hash[EV_BLOB_HASH_BYTES];

const unsigned char *bench_window(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    if (held_blob == NULL || memcmp(hash, held_hash, sizeof held_hash) != 0) return NULL;
    *bytes = held_blob_bytes;
    return held_blob;
}

void bench_hold_blob(const unsigned char *hash, const void *bytes, uint32_t length) {
    memset(held_hash, 0, sizeof held_hash);
    if (hash != NULL) memcpy(held_hash, hash, sizeof held_hash);
    held_blob = bytes;
    held_blob_bytes = length;
}

uint32_t bench_used(void) {
    const mcpserve_calls *calls = bench_calls();
    uint32_t used = 0;
    for (uint32_t index = 0; calls != NULL && index < MCPSERVE_CALLS_MAX; index++) {
        if (calls->calls[index].used == 1u) used++;
    }
    return used;
}
