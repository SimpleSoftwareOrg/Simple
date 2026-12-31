#include "lib/fmt/wsframe/src/wsframe_rules.h"

#include "lib/fmt/jutf8/jutf8.h"

enum {
    WSFRAME_CLOSE_APP_FIRST = 3000,
    WSFRAME_CLOSE_APP_LAST = 4999
};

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
    return 0x7FFFFFFFFFFFFFFFull;
}

void wsframe_put_be16(uint8_t *out, uint16_t value) {
    out[0] = (uint8_t)((value >> 8u) & 0xFFu);
    out[1] = (uint8_t)(value & 0xFFu);
}

void wsframe_put_be64(uint8_t *out, uint64_t value) {
    for (size_t index = 0u; index < 8u; index++) {
        uint32_t shift = (uint32_t)((7u - index) * 8u);
        out[index] = (uint8_t)((value >> shift) & 0xFFu);
    }
}
