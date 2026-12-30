#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/personmark/personmark.h"
#include "lib/fmt/personmark/tests/personmark_kit.h"

enum { GUARD_BYTES = 8, GUARD = 0xC3 };

static const uint8_t mark_small[PERSONMARK_BYTES] = {
    0xb0, 0x66, 0x53, 0x46, 0x0f, 0xdc, 0x3d, 0x4d, 0x29, 0xc6, 0x24, 0x59, 0x30, 0x0d, 0x28, 0x9b,
    0x2b, 0x41, 0x3c, 0x9d, 0x27, 0x36, 0xf1, 0xaf, 0x3d, 0xf1, 0x5c, 0x42, 0xf5, 0x24, 0xd0, 0xd8};

static const uint8_t mark_large[PERSONMARK_BYTES] = {
    0x10, 0x64, 0x47, 0x67, 0xff, 0xfd, 0x53, 0x21, 0xd6, 0xd8, 0x64, 0x83, 0x58, 0xbc, 0x33, 0x48,
    0xa7, 0x31, 0xd9, 0xac, 0x1c, 0x04, 0xae, 0xe6, 0xca, 0x61, 0xb7, 0x52, 0x9c, 0xe5, 0xc0, 0x05};

static const uint8_t mark_longest[PERSONMARK_BYTES] = {
    0x06, 0x63, 0xa9, 0x26, 0x49, 0xde, 0x2a, 0x68, 0x81, 0x27, 0x7e, 0xe3, 0xe3, 0x3d, 0x18, 0xb4,
    0x6e, 0x4b, 0x50, 0x78, 0xa9, 0x04, 0xbf, 0x53, 0xd6, 0xe8, 0xda, 0x92, 0x8c, 0x0d, 0x47, 0x12};

typedef struct pinned_row {
    const uint8_t *key;
    const uint8_t *version;
    core_str_t address;
    const uint8_t *mark;
} pinned_row;

static void check_row(ctest_t *test, const pinned_row *row) {
    uint8_t mark[PERSONMARK_BYTES + GUARD_BYTES];
    personmark_keys keys = personmark_kit_keys(row->key, NULL);
    memset(mark, GUARD, sizeof mark);
    CHECK(test, personmark_make(&keys, row->version, row->address, mark));
    CHECK(test, memcmp(mark, row->mark, PERSONMARK_BYTES) == 0);
    CHECK(test, personmark_is(&keys, row->mark, row->version, row->address));
    for (size_t place = PERSONMARK_BYTES; place < sizeof mark; place++) CHECK(test, mark[place] == GUARD);
}

static void t_small_letters(ctest_t *test) {
    pinned_row row = {personmark_kit_old_key, personmark_kit_version, core_str_from_cstr("ada@club.example"),
                      mark_small};
    check_row(test, &row);
}

static void t_large_letters_and_bytes_above_ascii(ctest_t *test) {
    pinned_row row = {personmark_kit_new_key, personmark_kit_next_version,
                      core_str_from_cstr("\xc3\x89va.B@Club.Example"), mark_large};
    check_row(test, &row);
}

static void t_the_longest_address(ctest_t *test) {
    static const char domain[] = "@club.example";
    char address[PERSONMARK_ADDRESS_MAX];
    size_t domain_bytes = sizeof domain - 1u;
    memset(address, 'x', sizeof address);
    memcpy(address + sizeof address - domain_bytes, domain, domain_bytes);
    pinned_row row = {personmark_kit_old_key, personmark_kit_version, {address, sizeof address}, mark_longest};
    check_row(test, &row);
}

CTEST_SUITE("personmark_pinned", {"the_mark_of_small_letters_is_pinned", t_small_letters},
            {"the_mark_of_large_letters_and_bytes_above_ascii_is_pinned", t_large_letters_and_bytes_above_ascii},
            {"the_mark_of_the_longest_address_is_pinned", t_the_longest_address})
