#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_time/text_time.h"

static char text_time_room[128];

static text_time_move text_time_an_hour_earlier(void) {
    return (text_time_move){.before = {.year = 2026, .month = 11, .day = 8, .hour = 23},
                            .after = {.year = 2026, .month = 11, .day = 8, .hour = 22, .minute = 30}};
}

static text_time_move text_time_another_day(void) {
    return (text_time_move){.before = {.year = 2026, .month = 12, .day = 31, .hour = 9},
                            .after = {.year = 2027, .month = 1, .day = 2, .hour = 9}};
}

static void text_time_becomes(ctest_t *test, const text_time_move *move, const char *text, const char *expected) {
    text_time_out out = {.text = text_time_room, .cap = sizeof text_time_room};
    CHECK(test, text_time_apply(core_str_from_cstr(text), move, &out));
    CHECK_EQ_MEM(test, out.text, out.used, expected, strlen(expected));
}

static void text_time_stays(ctest_t *test, const text_time_move *move, const char *text) {
    text_time_out out = {.text = text_time_room, .cap = sizeof text_time_room};
    CHECK(test, !text_time_apply(core_str_from_cstr(text), move, &out));
    CHECK_EQ_MEM(test, out.text, out.used, text, strlen(text));
}

static void t_text_time_changes_the_time_and_nothing_else(ctest_t *test) {
    const text_time_move move = text_time_an_hour_earlier();
    text_time_becomes(test, &move, "Doors 23:00, bring 23 friends", "Doors 22:30, bring 23 friends");
    text_time_becomes(test, &move, "23:00", "22:30");
    text_time_becomes(test, &move, "from 23:00. Until 23:00!", "from 22:30. Until 22:30!");
    text_time_becomes(test, &move, "23.00 h or 23.00h", "22.30 h or 22.30h");
    text_time_becomes(test, &move, "8.11 | 23.00 \xD1\x87.", "8.11 | 22.30 \xD1\x87.");
}

static void t_text_time_leaves_other_numbers(ctest_t *test) {
    const text_time_move move = text_time_an_hour_earlier();
    text_time_stays(test, &move, "Entry 23.00 EUR");
    text_time_stays(test, &move, "123:00 23:001 23:00:15 5:23:00");
    text_time_stays(test, &move, "22:00 and 23:30, 23:0");
    text_time_stays(test, &move, "");
    text_time_stays(test, &move, "On 8.11");
}

static void t_text_time_keeps_the_width(ctest_t *test) {
    const text_time_move later = {.before = {.hour = 9, .minute = 5}, .after = {.hour = 10, .minute = 0}};
    const text_time_move earlier = {.before = {.hour = 10}, .after = {.hour = 9}};
    text_time_becomes(test, &later, "9:05 / 09:05", "10:00 / 10:00");
    text_time_becomes(test, &earlier, "10:00", "09:00");
}

static void t_text_time_changes_the_date(ctest_t *test) {
    const text_time_move move = text_time_another_day();
    text_time_becomes(test, &move, "31.12 at 9:00", "02.01 at 9:00");
    text_time_becomes(test, &move, "31.12.2026", "02.01.2027");
    text_time_becomes(test, &move, "On 31.12. we dance", "On 02.01. we dance");
    text_time_stays(test, &move, "31.12.2025");
    text_time_stays(test, &move, "31.12.20261");
}

static void t_text_time_counts_the_places(ctest_t *test) {
    const text_time_move move = {.before = {.month = 11, .day = 8, .hour = 23}, .after = {.month = 11, .day = 9, .hour = 21}};
    text_time_out out = {.text = text_time_room, .cap = sizeof text_time_room};
    CHECK(test, text_time_apply(core_str_from_cstr("8.11 23:00, 23:00"), &move, &out));
    CHECK_EQ_U64(test, out.clocks, 2u);
    CHECK_EQ_U64(test, out.dates, 1u);
}

static void t_text_time_never_writes_past_the_room(ctest_t *test) {
    const text_time_move move = {.before = {.hour = 9}, .after = {.hour = 10}};
    text_time_out out = {.text = text_time_room, .cap = 6u};
    memset(text_time_room, '#', sizeof text_time_room);
    CHECK(test, !text_time_apply(core_str_from_cstr("At 9:00"), &move, &out));
    CHECK(test, out.overflow);
    CHECK_EQ_U64(test, out.used, 6u);
    CHECK_EQ_I64(test, text_time_room[6], '#');
}

CTEST_SUITE("text_time",
            {"changes_the_time_and_nothing_else", t_text_time_changes_the_time_and_nothing_else},
            {"leaves_other_numbers", t_text_time_leaves_other_numbers},
            {"keeps_the_width", t_text_time_keeps_the_width},
            {"changes_the_date", t_text_time_changes_the_date},
            {"counts_the_places", t_text_time_counts_the_places},
            {"never_writes_past_the_room", t_text_time_never_writes_past_the_room})
