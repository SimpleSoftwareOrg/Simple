#ifndef LIB_FMT_WSFRAME_SRC_WSFRAME_SHA1_H
#define LIB_FMT_WSFRAME_SRC_WSFRAME_SHA1_H

#include <stddef.h>
#include <stdint.h>

enum {
    WSFRAME_SHA1_DIGEST_BYTES = 20,
    WSFRAME_SHA1_BLOCK_BYTES = 64
};

typedef struct wsframe_sha1_state {
    uint32_t digest[5];
    uint64_t total_bytes;
    uint8_t block[WSFRAME_SHA1_BLOCK_BYTES];
    size_t block_len;
} wsframe_sha1_state;

void wsframe_sha1_init(wsframe_sha1_state *state);
void wsframe_sha1_update(wsframe_sha1_state *state, const uint8_t *data, size_t len);
void wsframe_sha1_finish(wsframe_sha1_state *state, uint8_t out[WSFRAME_SHA1_DIGEST_BYTES]);

#endif
