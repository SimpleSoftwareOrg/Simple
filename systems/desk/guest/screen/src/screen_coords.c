#include <string.h>

#include "lib/base/core/bytes.h"
#include "systems/desk/guest/screen/src/screen_glue.h"

static void screen_add_mod(uint64_t *rem, uint64_t add, uint64_t divisor, uint64_t *quot) {
    *rem += add;
    if (*rem >= divisor) {
        *rem -= divisor;
        *quot += 1u;
    }
}

static const uint64_t SCREEN_HALF_FACTOR = 2u;

static uint32_t screen_scale_axis(uint32_t pos, uint32_t scaled_dim, uint32_t guest_dim) {
    uint64_t numer = (uint64_t)pos * SCREEN_HALF_FACTOR + 1u;
    uint64_t divisor = (uint64_t)scaled_dim * SCREEN_HALF_FACTOR;
    uint64_t quot = 0;
    uint64_t rem = 0;
    uint32_t result = 0;
    uint64_t capped;
    for (uint32_t bit = 0; bit < CORE_BITS_OF_32; bit++) {
        uint64_t doubled = rem;
        quot <<= 1u;
        screen_add_mod(&rem, doubled, divisor, &quot);
        if (((guest_dim >> (CORE_BITS_OF_32 - 1u - bit)) & 1u) != 0u) {
            screen_add_mod(&rem, numer, divisor, &quot);
        }
    }
    capped = quot >= guest_dim ? (uint64_t)(guest_dim - 1u) : quot;
    memcpy(&result, &capped, sizeof result);
    return result;
}

bool screen_map_point(screen_size guest_size, screen_size scaled_size, screen_point scaled_point,
                      screen_point *guest_point) {
    if (guest_point == NULL) return false;
    if (guest_size.width == 0u || guest_size.height == 0u) return false;
    if (scaled_size.width == 0u || scaled_size.height == 0u) return false;
    if (scaled_point.pos_x >= scaled_size.width || scaled_point.pos_y >= scaled_size.height) return false;
    guest_point->pos_x = screen_scale_axis(scaled_point.pos_x, scaled_size.width, guest_size.width);
    guest_point->pos_y = screen_scale_axis(scaled_point.pos_y, scaled_size.height, guest_size.height);
    return true;
}
