#include "lib/fmt/deskplan/names/src/desknames_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

static size_t desknames_copy(core_str_t text, size_t start, unsigned char seq[4]) {
    size_t left = text.len - start;
    size_t count = left < 4u ? left : 4u;
    for (size_t idx = 0; idx < count; idx++) {
        seq[idx] = (unsigned char)text.ptr[start + idx];
    }
    return count;
}

desknames_letter_t desknames_letter(core_str_t text, size_t start) {
    unsigned char seq[4] = {0, 0, 0, 0};
    size_t count = desknames_copy(text, start, seq);
    size_t len = json_utf8_seq_len(seq, count);
    if (len == 0) {
        return (desknames_letter_t){(uint32_t)DESKNAMES_BROKEN + seq[0], 1u};
    }
    if (len == 1u) {
        return (desknames_letter_t){seq[0], 1u};
    }
    uint32_t code = (uint32_t)seq[0] & (0x7Fu >> len);
    for (size_t idx = 1; idx < len; idx++) {
        code = (code << 6) | ((uint32_t)seq[idx] & 0x3Fu);
    }
    return (desknames_letter_t){code, len};
}

bool desknames_in_ranges(uint32_t code, const desknames_range_t *ranges, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        if (code >= ranges[idx].first && code <= ranges[idx].last) {
            return true;
        }
    }
    return false;
}

bool desknames_is_hidden(core_str_t name, size_t pos, size_t len) {
    unsigned char seq[4] = {0, 0, 0, 0};
    for (size_t idx = 0; idx < len; idx++) {
        seq[idx] = (unsigned char)name.ptr[pos + idx];
    }
    return json_utf8_hidden(seq, len);
}
