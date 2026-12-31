#include <string.h>

#include "lib/drv/boxout/boxout.h"
#include "lib/drv/boxout/src/boxout_size.h"

enum { BOXOUT_LENGTH_BYTES = 8, BOXOUT_BYTE_BITS = 8 };

static bool boxout_chain(boxout *out, size_t count) {
    uint8_t next[SHA256_BYTES];
    if (!sha256_of(out->block, SHA256_BYTES + count, next)) {
        return false;
    }
    memcpy(out->block, next, sizeof next);
    return true;
}

static bool boxout_chain_length(boxout *out, uint64_t size) {
    for (uint32_t place = 0; place < BOXOUT_LENGTH_BYTES; place++) {
        out->block[SHA256_BYTES + place] = (size >> (place * BOXOUT_BYTE_BITS)) & UINT8_MAX;
    }
    return boxout_chain(out, BOXOUT_LENGTH_BYTES);
}

static bool boxout_chain_file(boxout *out, core_str_t name) {
    const ports_kfs_t *files = &out->config.files;
    uint64_t size = 0;
    if (!boxout_size(files, name, &size) || !boxout_chain_length(out, size)) {
        return false;
    }
    for (uint64_t offset = 0; offset < size; offset += BOXOUT_BLOCK_BYTES) {
        size_t wanted = size - offset < BOXOUT_BLOCK_BYTES ? (size_t)(size - offset) : BOXOUT_BLOCK_BYTES;
        size_t got = 0;
        ports_kfs_err_t result = files->ops->read_at(files->ctx, name, (ports_kfs_window_t){offset, out->block + SHA256_BYTES, wanted}, &got);
        if (result != PORTS_KFS_OK || got != wanted || !boxout_chain(out, got)) {
            return false;
        }
    }
    return true;
}

bool boxout_digest(boxout *out, uint8_t digest[SHA256_BYTES]) {
    if (out == NULL || digest == NULL || !out->ready || boxout_waits(out)) {
        return false;
    }
    memset(out->block, 0, SHA256_BYTES);
    if (!boxout_chain_file(out, out->config.names[BOXOUT_OUTPUT]) || !boxout_chain_file(out, out->config.names[BOXOUT_ERRORS])) {
        return false;
    }
    memcpy(digest, out->block, SHA256_BYTES);
    return true;
}
