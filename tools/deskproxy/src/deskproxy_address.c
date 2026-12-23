#include "tools/deskproxy/deskproxy.h"

typedef struct deskproxy_range {
    uint8_t start[4];
    uint8_t bits;
} deskproxy_range;

static const deskproxy_range closed_v4[] = {
    {{0, 0, 0, 0}, 8},
    {{10, 0, 0, 0}, 8},
    {{100, 64, 0, 0}, 10},
    {{127, 0, 0, 0}, 8},
    {{169, 254, 0, 0}, 16},
    {{172, 16, 0, 0}, 12},
    {{192, 0, 0, 0}, 24},
    {{192, 0, 2, 0}, 24},
    {{192, 88, 99, 0}, 24},
    {{192, 168, 0, 0}, 16},
    {{198, 18, 0, 0}, 15},
    {{198, 51, 100, 0}, 24},
    {{203, 0, 113, 0}, 24},
    {{224, 0, 0, 0}, 3},
};

static uint32_t deskproxy_first_word(const uint8_t bytes[4]) {
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | (uint32_t)bytes[3];
}

static bool deskproxy_within(uint32_t word, const deskproxy_range *range) {
    uint32_t shift = 32u - (uint32_t)range->bits;
    return (word >> shift) == (deskproxy_first_word(range->start) >> shift);
}

bool deskproxy_address_open(const pnet_addr_t *address) {
    if (address == NULL || address->family != PNET_V4) {
        return false;
    }
    uint32_t word = deskproxy_first_word(address->ip);
    for (size_t index = 0; index < sizeof closed_v4 / sizeof closed_v4[0]; index++) {
        if (deskproxy_within(word, &closed_v4[index])) {
            return false;
        }
    }
    return true;
}
