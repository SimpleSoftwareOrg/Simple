#include <stdint.h>

#include "systems/posting/shared/posting_utf8/posting_utf8.h"

typedef struct utf8_range {
    uint32_t first;
    uint32_t last;
} utf8_range;

static const utf8_range UTF8_UNSEEN[] = {
    {0x0000u, 0x0020u}, {0x007Fu, 0x00A0u}, {0x00ADu, 0x00ADu}, {0x034Fu, 0x034Fu}, {0x061Cu, 0x061Cu},
    {0x115Fu, 0x1160u}, {0x1680u, 0x1680u}, {0x17B4u, 0x17B5u}, {0x180Bu, 0x180Fu}, {0x2000u, 0x200Fu},
    {0x2028u, 0x202Fu}, {0x205Fu, 0x206Fu}, {0x2800u, 0x2800u}, {0x3000u, 0x3000u}, {0x3164u, 0x3164u},
    {0xFE00u, 0xFE0Fu}, {0xFEFFu, 0xFEFFu}, {0xFFA0u, 0xFFA0u}, {0xFFF0u, 0xFFFBu}, {0x1BCA0u, 0x1BCA3u},
    {0x1D173u, 0x1D17Au}, {0xE0000u, 0xE0FFFu}
};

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

static uint32_t utf8_code(const unsigned char *bytes, size_t width) {
    static const uint32_t lead_bits[5] = {0u, 0x7Fu, 0x1Fu, 0x0Fu, 0x07u};
    uint32_t code = bytes[0] & lead_bits[width];
    for (size_t index = 1u; index < width; index++) code = (code << 6) | (bytes[index] & 0x3Fu);
    return code;
}

static bool utf8_unseen(uint32_t code) {
    for (size_t index = 0; index < sizeof UTF8_UNSEEN / sizeof UTF8_UNSEEN[0]; index++) {
        if (code >= UTF8_UNSEEN[index].first && code <= UTF8_UNSEEN[index].last) return true;
    }
    return false;
}

bool posting_utf8_says_something(const char *bytes, size_t len) {
    const unsigned char *raw = (const unsigned char *)bytes;
    size_t offset = 0;
    if (bytes == NULL) return false;
    while (offset < len) {
        size_t width = utf8_step(raw, len, offset);
        if (width == 0u || !utf8_unseen(utf8_code(raw + offset, width))) return true;
        offset += width;
    }
    return false;
}
