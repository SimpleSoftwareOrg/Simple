#include "apps/club/face/month/tests/month_kit.h"
#include "ctest/ctest.h"

static void t_a_running_night_before_a_past_one_is_shown(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    month_kit_row past_rows[1] = {month_kit_make("p1", "Past Fifteenth", "2027-01-15", "completed")};
    month_kit_row coming_rows[1] = {month_kit_make("c1", "Still Running", "2027-01-14", "open")};
    month_kit_rows coming = {.rows = coming_rows, .count = 1};
    month_kit_rows past = {.rows = past_rows, .count = 1};
    CHECK(test, month_kit_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 2);
    CHECK_EQ_STR(test, month_kit_seen.entries[0].day, "2027-01-14");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].title, "Still Running");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].day, "2027-01-15");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].title, "Past Fifteenth");
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.chosen, "2027-01-14");
}

static void t_on_the_same_day_past_stands_before_coming(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    month_kit_row past_rows[1] = {month_kit_make("p1", "Earlier Same Day", "2027-01-16", "completed")};
    month_kit_row coming_rows[1] = {month_kit_make("c1", "Later Same Day", "2027-01-16", "open")};
    month_kit_rows coming = {.rows = coming_rows, .count = 1};
    month_kit_rows past = {.rows = past_rows, .count = 1};
    CHECK(test, month_kit_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 2);
    CHECK_EQ_STR(test, month_kit_seen.entries[0].title, "Earlier Same Day");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].title, "Later Same Day");
}

static void t_forty_and_twenty_on_the_same_day_stay_bounded(ctest_t *test) {
    static month_kit_row coming_rows[40];
    static month_kit_row past_rows[20];
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    for (uint32_t index = 0; index < 60; index++) {
        month_kit_row item = month_kit_make(month_kit_numbered("sd", index + 1u), "Same Day", "2027-01-16", index < 20 ? "completed" : "open");
        if (index < 20) past_rows[index] = item;
        else coming_rows[index - 20u] = item;
    }
    month_kit_rows coming = {.rows = coming_rows, .count = 40};
    month_kit_rows past = {.rows = past_rows, .count = 20};
    CHECK(test, month_kit_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 60);
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].event, "sd1");
    CHECK_EQ_STR(test, month_kit_seen.entries[19].event, "sd20");
    CHECK_EQ_STR(test, month_kit_seen.entries[20].event, "sd21");
    CHECK_EQ_STR(test, month_kit_seen.entries[59].event, "sd60");
}

static void t_the_nights_after_the_month_stand_below_it(ctest_t *test) {
    int64_t now = month_kit_utc("2026-12-28", 18, 0);
    month_kit_row rows[4] = {month_kit_make("c1", "Cedar Night", "2026-12-30", "open"), month_kit_make("c2", "Year End", "2026-12-31", "open"),
                              month_kit_make("c3", "Harbour Sound", "2027-01-01", "open"), month_kit_make("c4", "Lantern Room", "2027-02-06", "completed")};
    month_kit_rows coming = {.rows = rows, .count = 4};
    month_kit_rows past = {0};
    CHECK(test, month_kit_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 4);
    CHECK_EQ_U64(test, month_kit_seen.later_count, 2);
    CHECK_EQ_STR(test, month_kit_seen.later[0].event, "c3");
    CHECK_EQ_STR(test, month_kit_seen.later[0].title, "Harbour Sound");
    CHECK_EQ_STR(test, month_kit_seen.later[0].day, "2027-01-01");
    CHECK_EQ_STR(test, month_kit_seen.later[0].link, "night:2027-01-01");
    CHECK_EQ_STR(test, month_kit_seen.later[1].day, "2027-02-06");
}

static void t_the_month_is_that_of_the_chosen_day(ctest_t *test) {
    int64_t now = month_kit_utc("2026-12-28", 18, 0);
    month_kit_row rows[2] = {month_kit_make("c1", "Harbour Sound", "2027-01-02", "open"), month_kit_make("c2", "Lantern Room", "2027-01-31", "open")};
    month_kit_rows coming = {.rows = rows, .count = 2};
    month_kit_rows past = {0};
    CHECK(test, month_kit_run_both(&coming, &past, now));
    CHECK_EQ_STR(test, month_kit_seen.chosen, "2027-01-02");
    CHECK_EQ_U64(test, month_kit_seen.later_count, 0);
}

static void t_a_coming_night_keeps_its_whole_name(ctest_t *test) {
    month_kit_row early = month_kit_make("p1", "Lantern Room with friends", "2026-12-10", "completed");
    month_kit_row rows[2] = {month_kit_make("c1", "Cedar Night with friends", "2026-12-30", "open"),
                             month_kit_make("c2", "Harbour Sound with friends", "2027-01-01", "open")};
    early.title_short = "Lantern Room";
    rows[0].title_short = "Cedar Night";
    rows[1].title_short = "Harbour Sound";
    month_kit_rows coming = {.rows = rows, .count = 2};
    month_kit_rows past = {.rows = &early, .count = 1};
    CHECK(test, month_kit_run_both(&coming, &past, month_kit_utc("2026-12-28", 18, 0)));
    CHECK_EQ_STR(test, month_kit_seen.entries[0].title, "Lantern Room");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].title, "Cedar Night with friends");
    CHECK_EQ_STR(test, month_kit_seen.entries[2].title, "Harbour Sound with friends");
    CHECK_EQ_STR(test, month_kit_seen.later[0].title, "Harbour Sound");
}

CTEST_SUITE("month_merge",
            {"a_running_night_before_a_past_one_is_shown", t_a_running_night_before_a_past_one_is_shown},
            {"on_the_same_day_past_stands_before_coming", t_on_the_same_day_past_stands_before_coming},
            {"forty_and_twenty_on_the_same_day_stay_bounded", t_forty_and_twenty_on_the_same_day_stay_bounded},
            {"the_nights_after_the_month_stand_below_it", t_the_nights_after_the_month_stand_below_it},
            {"the_month_is_that_of_the_chosen_day", t_the_month_is_that_of_the_chosen_day},
            {"a_coming_night_keeps_its_whole_name", t_a_coming_night_keeps_its_whole_name})
