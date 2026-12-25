#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/usekey/tests/usekey_kit.h"

enum { NOWHERE_PIECE = 8, NOWHERE_HEX = 16, NOWHERE_RUN_S = 3 * USEKEY_DAY_S, NOWHERE_HALF_HOUR_S = 1800 };

static usekey_kit nowhere_kit;
static char nowhere_text[USEMARK_TICKET_SIGNS + 1];

static void format_hex_pair(const uint8_t *bytes, char lower[NOWHERE_HEX], char upper[NOWHERE_HEX]) {
    static const char low[] = "0123456789abcdef";
    static const char high[] = "0123456789ABCDEF";
    for (size_t idx = 0; idx < NOWHERE_PIECE; idx++) {
        lower[idx * 2u] = low[bytes[idx] >> 4u];
        lower[idx * 2u + 1u] = low[bytes[idx] & 15u];
        upper[idx * 2u] = high[bytes[idx] >> 4u];
        upper[idx * 2u + 1u] = high[bytes[idx] & 15u];
    }
}

static bool has_any_slice(const void *area, size_t area_bytes, const uint8_t key[USEMARK_KEY_BYTES]) {
    char lower[NOWHERE_HEX];
    char upper[NOWHERE_HEX];
    for (size_t start = 0; start + NOWHERE_PIECE <= USEMARK_KEY_BYTES; start++) {
        format_hex_pair(key + start, lower, upper);
        if (usekey_kit_has_bytes(area, area_bytes, key + start, NOWHERE_PIECE)) return true;
        if (usekey_kit_has_bytes(area, area_bytes, lower, NOWHERE_HEX)) return true;
        if (usekey_kit_has_bytes(area, area_bytes, upper, NOWHERE_HEX)) return true;
    }
    return false;
}

static bool nowhere_is_die_sec(int64_t sec) {
    return sec == 50000 || sec == 100000 || sec == 150000 || sec == 200000;
}

static void nowhere_check_keys(ctest_t *test) {
    uint8_t pattern[USEMARK_KEY_BYTES];
    for (uint32_t num = 1; num <= nowhere_kit.filled; num++) {
        usekey_kit_fill_pattern(num, pattern);
        CHECK(test, !has_any_slice(nowhere_kit.journal, nowhere_kit.journal_bytes, pattern));
        CHECK(test, !has_any_slice(&nowhere_kit.key.settings, sizeof nowhere_kit.key.settings, pattern));
        CHECK(test, !has_any_slice(nowhere_kit.key.settings.place, strlen(nowhere_kit.key.settings.place), pattern));
    }
}

static void t_the_key_is_nowhere(ctest_t *test) {
    usekey_kit_open(&nowhere_kit);
    for (int64_t sec = 0; sec <= NOWHERE_RUN_S; sec++) {
        if (nowhere_is_die_sec(sec)) usekey_kit_gate_dies(&nowhere_kit);
        usekey_kit_turn(&nowhere_kit, (int64_t)USEKEY_KIT_MIDNIGHT + USEKEY_DAY_S / 2 + sec);
        if (sec % NOWHERE_HALF_HOUR_S == 0) (void)usekey_kit_ticket(&nowhere_kit, USEMARK_ON, nowhere_text);
    }
    CHECK_EQ_U64(test, nowhere_kit.filled, 4);
    CHECK_EQ_U64(test, nowhere_kit.got, 30);
    CHECK_EQ_U64(test, nowhere_kit.lines_said, 0);
    nowhere_check_keys(test);
    usekey_close(&nowhere_kit.key);
    CHECK(test, usekey_kit_is_zero(&nowhere_kit.key, sizeof nowhere_kit.key));
}

CTEST_SUITE("usekey_nowhere", {"the_key_is_nowhere", t_the_key_is_nowhere})
