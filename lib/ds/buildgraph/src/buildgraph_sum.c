#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"
#include "lib/fmt/sha256/sha256.h"

void buildgraph_sum_start(buildgraph_sum *sum) {
    sum->length = 0;
    sum->failed = false;
}

static bool fold_sum(buildgraph_sum *sum) {
    if (!sha256_of(sum->bytes, BUILDGRAPH_SUM_BYTES, sum->bytes)) {
        sum->failed = true;
        return false;
    }
    sum->length = BUILDGRAPH_DIGEST_BYTES;
    return true;
}

void buildgraph_sum_bytes(buildgraph_sum *sum, const void *data, size_t length) {
    const uint8_t *cursor = data;
    while (length > 0 && !sum->failed) {
        size_t room = BUILDGRAPH_SUM_BYTES - sum->length;
        size_t take;
        if (room == 0) {
            if (!fold_sum(sum)) return;
            room = BUILDGRAPH_SUM_BYTES - sum->length;
        }
        take = length < room ? length : room;
        memcpy(sum->bytes + sum->length, cursor, take);
        sum->length += take;
        cursor += take;
        length -= take;
    }
}

void buildgraph_sum_number(buildgraph_sum *sum, uint64_t value) {
    uint8_t bytes[8];
    for (size_t index = 0; index < 8; index++) {
        bytes[index] = (value >> (index * 8u)) & UINT8_MAX;
    }
    buildgraph_sum_bytes(sum, bytes, sizeof bytes);
}

void buildgraph_sum_text(buildgraph_sum *sum, core_str_t text) {
    buildgraph_sum_number(sum, text.len);
    buildgraph_sum_bytes(sum, text.ptr, text.len);
}

bool buildgraph_sum_end(buildgraph_sum *sum, buildgraph_digest *digest) {
    if (sum->failed || !sha256_of(sum->bytes, sum->length, digest->bytes)) {
        sum->failed = true;
        memset(digest->bytes, 0, sizeof digest->bytes);
        return false;
    }
    return true;
}
