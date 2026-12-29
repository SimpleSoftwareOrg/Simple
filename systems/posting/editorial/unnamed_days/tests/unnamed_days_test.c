#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/unnamed_days/unnamed_days.h"

enum { UNNAMED_TEST_DAY_S = 86400, UNNAMED_TEST_HOUR_S = 3600, UNNAMED_TEST_ROOM = 512 };

static week_watch_state unnamed_test_week;
static uint8_t unnamed_test_ids[2][WEEK_WATCH_ID_BYTES] = {{1}, {2}};
static char unnamed_test_room[UNNAMED_TEST_ROOM];

static int64_t unnamed_test_utc(uint8_t month, uint8_t day, int32_t hour) {
    const int32_t year = month == 12u ? 2026 : 2027;
    return (int64_t)posting_zone_day_from_civil(year, month, day) * UNNAMED_TEST_DAY_S + (int64_t)hour * UNNAMED_TEST_HOUR_S;
}

static void unnamed_test_night(uint32_t slot, int64_t start_utc, int32_t hours) {
    week_watch_event *event = &unnamed_test_week.events[slot];
    memcpy(event->event_id, unnamed_test_ids[slot], WEEK_WATCH_ID_BYTES);
    event->start_utc = start_utc;
    event->end_utc = start_utc + (int64_t)hours * UNNAMED_TEST_HOUR_S;
    event->has_core = 1u;
}

static const char *unnamed_test_said(const char *text, uint32_t count) {
    posting_view_buf words = {.data = unnamed_test_room, .cap = sizeof unnamed_test_room - 1u};
    const unnamed_days_ask ask = {.week = &unnamed_test_week, .event_ids = unnamed_test_ids[0], .count = count, .text = core_str_from_cstr(text),
                                  .start_utc = unnamed_test_utc(12, 21, 18), .now_utc = unnamed_test_utc(12, 20, 12), .lead = ""};
    memset(unnamed_test_room, 0, sizeof unnamed_test_room);
    if (!unnamed_days_put(&words, &ask) && words.used != 0u) return "words without an answer";
    return unnamed_test_room;
}

static void t_a_day_outside_the_seven_days_is_asked_about(ctest_t *test) {
    memset(&unnamed_test_week, 0, sizeof unnamed_test_week);
    CHECK_EQ_STR(test, unnamed_test_said("New Year on 31.12!", 0u),
                 "The text speaks of Thursday, 31 December 2026."
                 " If the calendar has an event on that day, name it with `events`, or nobody is told when it changes.");
    CHECK_EQ_STR(test, unnamed_test_said("Come on 28 December", 0u),
                 "The text speaks of Monday, 28 December 2026."
                 " If the calendar has an event on that day, name it with `events`, or nobody is told when it changes.");
    CHECK_EQ_STR(test, unnamed_test_said("Come on 21 December, on 27 December or today", 0u), "");
    CHECK_EQ_STR(test, unnamed_test_said("It was fine on 19.12.2026", 0u), "");
    CHECK_EQ_STR(test, unnamed_test_said("No day here, only 22:30", 0u), "");
    CHECK_EQ_STR(test, unnamed_test_said("", 0u), "");
}

static void t_a_named_night_covers_its_days(ctest_t *test) {
    memset(&unnamed_test_week, 0, sizeof unnamed_test_week);
    unnamed_test_night(0u, unnamed_test_utc(12, 31, 20), 10);
    unnamed_test_night(1u, unnamed_test_utc(1, 8, 20), 2);
    CHECK_EQ_STR(test, unnamed_test_said("31.12 until 01.01", 1u), "");
    CHECK_EQ_STR(test, unnamed_test_said("31.12 and 8.1", 1u),
                 "The text speaks of Friday, 8 January 2027."
                 " If the calendar has an event on that day, name it with `events`, or nobody is told when it changes.");
    CHECK_EQ_STR(test, unnamed_test_said("31.12 and 8.1", 2u), "");
}

static void t_the_day_is_that_of_the_venue(ctest_t *test) {
    memset(&unnamed_test_week, 0, sizeof unnamed_test_week);
    unnamed_test_week.zone = (posting_zone_setting){.std_offset_s = 7200, .dst_offset_s = 7200, .dst_start_month = 3, .dst_end_month = 10};
    unnamed_test_night(0u, unnamed_test_utc(12, 30, 22), 1);
    CHECK_EQ_STR(test, unnamed_test_said("On 31.12", 1u), "");
    CHECK(test, strstr(unnamed_test_said("On 30.12", 1u), "30 December 2026") != NULL);
}

static void t_a_night_the_book_does_not_hold_stops_the_question(ctest_t *test) {
    memset(&unnamed_test_week, 0, sizeof unnamed_test_week);
    CHECK_EQ_STR(test, unnamed_test_said("On 31.12", 1u), "");
}

static void t_three_days_are_written_out(ctest_t *test) {
    memset(&unnamed_test_week, 0, sizeof unnamed_test_week);
    CHECK_EQ_STR(test, unnamed_test_said("1.1 and 2.1", 0u),
                 "The text speaks of Friday, 1 January 2027 and of Saturday, 2 January 2027."
                 " If the calendar has events on those days, name them with `events`, or nobody is told when they change.");
    CHECK_EQ_STR(test, unnamed_test_said("1.1, 2.1, 3.1", 0u),
                 "The text speaks of Friday, 1 January 2027, of Saturday, 2 January 2027 and of Sunday, 3 January 2027."
                 " If the calendar has events on those days, name them with `events`, or nobody is told when they change.");
    CHECK_EQ_STR(test, unnamed_test_said("1.1, 2.1, 3.1, 4.1, 5.1", 0u),
                 "The text speaks of Friday, 1 January 2027, of Saturday, 2 January 2027, of Sunday, 3 January 2027 and of more days."
                 " If the calendar has events on those days, name them with `events`, or nobody is told when they change.");
}

static void t_a_text_with_too_many_days_says_so(ctest_t *test) {
    memset(&unnamed_test_week, 0, sizeof unnamed_test_week);
    CHECK_EQ_STR(test, unnamed_test_said("20.12, 21.12, 22.12, 23.12, 24.12, 25.12, 26.12, 27.12, 31.12", 0u),
                 "The text speaks of Sunday, 20 December 2026."
                 " If the calendar has an event on that day, name it with `events`, or nobody is told when it changes."
                 " The text has more dates than are checked here: look at the others yourself, and name their nights with `events`.");
    CHECK_EQ_STR(test, unnamed_test_said("19.12.2026, 21.12, 22.12, 23.12, 24.12, 25.12, 26.12, 27.12, 31.12", 0u),
                 "The text has more dates than are checked here: look at the others yourself, and name their nights with `events`.");
    CHECK_EQ_STR(test, unnamed_test_said("Open on 27, 28, 29, 30 and 31 December", 0u),
                 "The text has more dates than are checked here: look at the others yourself, and name their nights with `events`.");
    CHECK_EQ_STR(test, unnamed_test_said("19.12.2026, 21.12, 22.12, 23.12, 24.12, 25.12, 26.12, 27.12", 0u), "");
}

CTEST_SUITE("unnamed_days",
            {"a_day_outside_the_seven_days_is_asked_about", t_a_day_outside_the_seven_days_is_asked_about},
            {"a_named_night_covers_its_days", t_a_named_night_covers_its_days},
            {"the_day_is_that_of_the_venue", t_the_day_is_that_of_the_venue},
            {"a_night_the_book_does_not_hold_stops_the_question", t_a_night_the_book_does_not_hold_stops_the_question},
            {"three_days_are_written_out", t_three_days_are_written_out},
            {"a_text_with_too_many_days_says_so", t_a_text_with_too_many_days_says_so})
