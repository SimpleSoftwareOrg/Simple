#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/doorsign/doortalk.h"

enum { ADA = 0xA1, BEN = 0xB2 };

static const int64_t minutes_us = INT64_C(300000000);
static const int64_t start_us = INT64_C(1767225600000000);
static doortalk_table table;
static doortalk_open got;

static bool add(uint8_t browser, uint8_t challenge, int64_t now_us) {
    doortalk_open row = {.until_us = doortalk_open_end(now_us), .act = 900, .number = 3, .purpose = 2};
    memset(row.browser, browser, sizeof row.browser);
    memset(row.challenge, challenge, sizeof row.challenge);
    memset(row.note, 0x33, sizeof row.note);
    return doortalk_open_add(&table, &row, now_us);
}

static bool take(uint8_t browser, uint8_t challenge, int64_t now_us) {
    uint8_t browser_bytes[DOORTALK_RANDOM_BYTES];
    uint8_t challenge_bytes[DOORTALK_RANDOM_BYTES];
    doortalk_ticket ticket = {browser_bytes, challenge_bytes, now_us};
    memset(browser_bytes, browser, sizeof browser_bytes);
    memset(challenge_bytes, challenge, sizeof challenge_bytes);
    return doortalk_open_take(&table, &ticket, &got);
}

static void clear(void) { memset(&table, 0, sizeof table); }

static void a_row_is_taken_once(ctest_t *test) {
    static const doortalk_table empty;
    clear();
    CHECK(test, add(ADA, 1, start_us) && take(ADA, 1, start_us));
    CHECK(test, got.act == 900u && got.number == 3u && got.purpose == 2u && got.note[31] == 0x33);
    CHECK_EQ_I64(test, got.until_us, start_us + minutes_us);
    CHECK(test, !take(ADA, 1, start_us) && got.act == 0u);
    CHECK(test, memcmp(&table, &empty, sizeof table) == 0);
}

static void another_browser_does_not_get_it(ctest_t *test) {
    clear();
    CHECK(test, add(ADA, 1, start_us) && !take(BEN, 1, start_us));
    CHECK(test, !take(ADA, 2, start_us) && take(ADA, 1, start_us));
}

static void five_minutes(ctest_t *test) {
    clear();
    CHECK(test, add(ADA, 1, start_us) && take(ADA, 1, start_us + minutes_us - 1));
    CHECK(test, add(ADA, 1, start_us) && !take(ADA, 1, start_us + minutes_us));
    CHECK_EQ_U64(test, table.count, 0);
}

static void a_clock_that_was_set_back(ctest_t *test) {
    clear();
    CHECK(test, add(ADA, 1, start_us) && !take(ADA, 1, start_us - 1));
    CHECK_EQ_U64(test, table.count, 0);
}

static void the_oldest_of_the_same_browser_goes_first(ctest_t *test) {
    clear();
    CHECK(test, add(BEN, 1, start_us) && add(ADA, 2, start_us));
    for (uint8_t index = 3; index <= DOORTALK_OPEN_MOST; index++) {
        CHECK(test, add(BEN, index, start_us));
    }
    CHECK(test, add(ADA, 99, start_us));
    CHECK_EQ_U64(test, table.count, DOORTALK_OPEN_MOST);
    CHECK(test, !take(ADA, 2, start_us) && take(BEN, 1, start_us) && take(ADA, 99, start_us));
}

static void a_full_table_refuses_a_new_browser(ctest_t *test) {
    static doortalk_table before;
    clear();
    for (uint8_t index = 1; index <= DOORTALK_OPEN_MOST; index++) {
        CHECK(test, add(ADA, index, start_us));
    }
    before = table;
    CHECK(test, !add(BEN, 1, start_us));
    CHECK(test, memcmp(&table, &before, sizeof table) == 0);
    CHECK(test, add(BEN, 1, start_us + minutes_us));
    CHECK_EQ_U64(test, table.count, 1);
}

static void the_last_time(ctest_t *test) {
    CHECK_EQ_I64(test, doortalk_open_end(INT64_MAX - 1), INT64_MAX);
    CHECK_EQ_I64(test, doortalk_open_end(INT64_MAX - minutes_us), INT64_MAX);
    CHECK_EQ_I64(test, doortalk_open_end(0), minutes_us);
}

CTEST_SUITE("doortalk_open", {"a_row_is_taken_once", a_row_is_taken_once},
    {"another_browser_does_not_get_it", another_browser_does_not_get_it}, {"five_minutes", five_minutes},
    {"a_clock_that_was_set_back", a_clock_that_was_set_back},
    {"the_oldest_of_the_same_browser_goes_first", the_oldest_of_the_same_browser_goes_first},
    {"a_full_table_refuses_a_new_browser", a_full_table_refuses_a_new_browser}, {"the_last_time", the_last_time})
