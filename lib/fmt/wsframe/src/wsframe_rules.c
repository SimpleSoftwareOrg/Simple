#include "lib/fmt/wsframe/src/wsframe_rules.h"

#include "lib/base/core/bytes.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    WSFRAME_CLOSE_APP_FIRST = 3000,
    WSFRAME_CLOSE_APP_LAST = 4999
};

static const uint64_t WSFRAME_LENGTH_MAX = 0x7FFFFFFFFFFFFFFFull;

bool wsframe_utf8_valid(const uint8_t *bytes, size_t len) {
    size_t offset = 0u;
    while (offset < len) {
        if (bytes[offset] < UTF8_ONE_BYTE_LIMIT) {
            offset++;
            continue;
        }
        size_t step = json_utf8_seq_len(bytes + offset, len - offset);
        if (step == 0u) {
            return false;
        }
        offset += step;
    }
    return true;
}

bool wsframe_close_code_valid(uint16_t code) {
    if (code >= WSFRAME_CLOSE_NORMAL && code <= WSFRAME_CLOSE_UNSUPPORTED) {
        return true;
    }
    if (code >= WSFRAME_CLOSE_BAD_DATA && code <= WSFRAME_CLOSE_INTERNAL) {
        return true;
    }
    return code >= WSFRAME_CLOSE_APP_FIRST && code <= WSFRAME_CLOSE_APP_LAST;
}

bool wsframe_bytes_valid(wsframe_bytes bytes) {
    return bytes.len == 0u || bytes.ptr != NULL;
}

uint64_t wsframe_length_max(void) {
    return WSFRAME_LENGTH_MAX;
}

void wsframe_put_be16(uint8_t *out, uint16_t value) {
    core_store_be16(out, value);
}

void wsframe_put_be64(uint8_t *out, uint64_t value) {
    core_store_be64(out, value);
}
