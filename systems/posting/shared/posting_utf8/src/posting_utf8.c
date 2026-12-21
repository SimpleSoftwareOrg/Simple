#include "systems/posting/shared/posting_utf8/posting_utf8.h"

static size_t utf8_two(const unsigned char *bytes, size_t len, size_t offset) {
    return offset + 2u <= len && (bytes[offset + 1u] & 0xC0u) == 0x80u ? 2u : 0u;
}

static size_t utf8_three(const unsigned char *bytes, size_t len, size_t offset) {
    unsigned char lead = bytes[offset];
    unsigned char second;
    if (offset + 3u > len) return 0u;
    second = bytes[offset + 1u];
    if ((lead == 0xE0u && second < 0xA0u) || (lead == 0xEDu && second > 0x9Fu)) return 0u;
    if ((second & 0xC0u) != 0x80u || (bytes[offset + 2u] & 0xC0u) != 0x80u) return 0u;
    return 3u;
}

static size_t utf8_four(const unsigned char *bytes, size_t len, size_t offset) {
    unsigned char lead = bytes[offset];
    unsigned char second;
    if (offset + 4u > len) return 0u;
    second = bytes[offset + 1u];
    if ((lead == 0xF0u && second < 0x90u) || (lead == 0xF4u && second > 0x8Fu)) return 0u;
    if ((second & 0xC0u) != 0x80u || (bytes[offset + 2u] & 0xC0u) != 0x80u) return 0u;
    return (bytes[offset + 3u] & 0xC0u) == 0x80u ? 4u : 0u;
}

static size_t utf8_step(const unsigned char *bytes, size_t len, size_t offset) {
    unsigned char lead = bytes[offset];
    if (lead < 0x80u) return 1u;
    if (lead >= 0xC2u && lead <= 0xDFu) return utf8_two(bytes, len, offset);
    if (lead >= 0xE0u && lead <= 0xEFu) return utf8_three(bytes, len, offset);
    if (lead >= 0xF0u && lead <= 0xF4u) return utf8_four(bytes, len, offset);
    return 0u;
}

size_t posting_utf8_prefix(const char *bytes, size_t len, size_t limit) {
    const unsigned char *raw = (const unsigned char *)bytes;
    size_t bound = len < limit ? len : limit;
    size_t offset = 0;
    if (bytes == NULL || bound == 0) return 0;
    while (offset < bound) {
        size_t width = utf8_step(raw, bound, offset);
        if (width == 0 || raw[offset] == 0) break;
        offset += width;
    }
    return offset;
}
