#include "lib/io/posix_twin/tests/ptwin_kit.h"

#include <string.h>

uint64_t ptwin_kit_random(uint64_t *seed, uint64_t below) {
    *seed ^= *seed << 13u;
    *seed ^= *seed >> 7u;
    *seed ^= *seed << 17u;
    return (*seed >> 32u) % below;
}

ptwin_kit_write ptwin_kit_any_write(uint64_t *seed, size_t view_bytes) {
    const size_t len = ptwin_kit_random(seed, PTWIN_KIT_WRITE_MOST) + 1u;
    const size_t offset = ptwin_kit_random(seed, view_bytes - len + 1u);
    const uint64_t byte = ptwin_kit_random(seed, 256u);
    return (ptwin_kit_write){.offset = offset, .len = len, .byte = byte <= UINT8_MAX ? (byte & UINT8_MAX) : 0u};
}

void ptwin_kit_put(uint8_t *view, ptwin_kit_write what) {
    memset(view + what.offset, what.byte, what.len);
}
