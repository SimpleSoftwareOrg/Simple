#include "ctest/ctest.h"
#include "tools/deskproxy/deskproxy.h"

typedef struct deskproxy_block {
    uint32_t first;
    uint32_t last;
    bool below_open;
    bool above_open;
} deskproxy_block;

static bool deskproxy_v4_is_open(uint32_t word) {
    pnet_addr_t address = {PNET_V4, {0}};
    address.ip[0] = (uint8_t)(word >> 24);
    address.ip[1] = (uint8_t)(word >> 16 & 0xffu);
    address.ip[2] = (uint8_t)(word >> 8 & 0xffu);
    address.ip[3] = (uint8_t)(word & 0xffu);
    return deskproxy_address_open(&address);
}

static void deskproxy_closed_v4_blocks(ctest_t *test) {
    static const deskproxy_block blocks[] = {
        {0x00000000u, 0x00ffffffu, false, true}, {0x0a000000u, 0x0affffffu, true, true},
        {0x64400000u, 0x647fffffu, true, true},  {0x7f000000u, 0x7fffffffu, true, true},
        {0xa9fe0000u, 0xa9feffffu, true, true},  {0xac100000u, 0xac1fffffu, true, true},
        {0xc0000000u, 0xc00000ffu, true, true},  {0xc0000200u, 0xc00002ffu, true, true},
        {0xc0586300u, 0xc05863ffu, true, true},  {0xc0a80000u, 0xc0a8ffffu, true, true},
        {0xc6120000u, 0xc613ffffu, true, true},  {0xc6336400u, 0xc63364ffu, true, true},
        {0xcb007100u, 0xcb0071ffu, true, true},  {0xe0000000u, 0xffffffffu, true, false},
    };
    for (size_t index = 0; index < sizeof blocks / sizeof blocks[0]; index++) {
        const deskproxy_block *block = &blocks[index];
        CHECK(test, !deskproxy_v4_is_open(block->first));
        CHECK(test, !deskproxy_v4_is_open(block->last));
        CHECK(test, !deskproxy_v4_is_open(block->first + (block->last - block->first) / 2u));
        CHECK(test, !block->below_open || deskproxy_v4_is_open(block->first - 1u));
        CHECK(test, !block->above_open || deskproxy_v4_is_open(block->last + 1u));
    }
}

static void deskproxy_public_v4(ctest_t *test) {
    CHECK(test, deskproxy_v4_is_open(0x08080808u));
    CHECK(test, deskproxy_v4_is_open(0x5db8d822u));
}

static void deskproxy_every_v6(ctest_t *test) {
    static const pnet_addr_t closed[] = {
        {PNET_V6, {0x26, 0x06, 0x28, 0x00, 0x02, 0x20, 0x00, 0x01, 0, 0, 0, 0, 0, 0, 0, 1}},
        {PNET_V6, {0x20, 0x01, 0x48, 0x60, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x88, 0x88}},
        {PNET_V6, {0x08, 0x08, 0x08, 0x08, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}},
        {PNET_V6, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}},
        {PNET_V6, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 8, 8, 8, 8}},
        {PNET_V6, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 127, 0, 0, 1}},
        {PNET_V6, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 8}},
        {PNET_V6, {0, 0x64, 0xff, 0x9b, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 1}},
        {PNET_V6, {0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}},
        {PNET_V6, {0xfd, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}},
        {PNET_V6, {0xff, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}},
    };
    for (size_t index = 0; index < sizeof closed / sizeof closed[0]; index++) {
        CHECK(test, !deskproxy_address_open(&closed[index]));
    }
}

static void deskproxy_unknown_family(ctest_t *test) {
    pnet_addr_t address = {0u, {8, 8, 8, 8}};
    CHECK(test, !deskproxy_address_open(&address));
    address.family = 7u;
    CHECK(test, !deskproxy_address_open(&address));
    CHECK(test, !deskproxy_address_open(NULL));
}

CTEST_SUITE("deskproxy_address", {"closed_v4_blocks", deskproxy_closed_v4_blocks}, {"public_v4", deskproxy_public_v4},
            {"every_v6", deskproxy_every_v6}, {"unknown_family", deskproxy_unknown_family})
