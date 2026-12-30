#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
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

static size_t utf8_step(const unsigned char *bytes, size_t len) {
    return bytes[0] < UTF8_ONE_BYTE_LIMIT ? 1u : json_utf8_seq_len(bytes, len);
}

size_t posting_utf8_prefix(const char *bytes, size_t len, size_t limit) {
    const unsigned char *raw = (const unsigned char *)bytes;
    size_t bound = len < limit ? len : limit;
    size_t offset = 0;
    if (bytes == NULL || bound == 0) return 0;
    while (offset < bound) {
        size_t width = utf8_step(raw + offset, bound - offset);
        if (width == 0 || raw[offset] == 0) break;
        offset += width;
    }
    return offset;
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
        size_t width = utf8_step(raw + offset, len - offset);
        if (width == 0u || !utf8_unseen(json_utf8_character(raw + offset, width))) return true;
        offset += width;
    }
    return false;
}
