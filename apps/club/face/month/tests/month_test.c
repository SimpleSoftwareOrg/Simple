#include <string.h>

#include "apps/club/face/month/tests/month_kit.h"
#include "ctest/ctest.h"
#include "lib/view/words/words.h"

static void t_table_is_sound_and_all_facts(ctest_t *test) {
    CHECK(test, rows_table_sound(&month_table));
    CHECK(test, rows_table_facts(&month_table));
}

static void t_the_count_is_of_nights_not_events(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    static month_kit_row eight[8];
    eight[0] = month_kit_make("e1", "One", "2027-01-16", "open");
    eight[1] = month_kit_make("e2", "Two", "2027-01-16", "open");
    eight[2] = month_kit_make("e3", "Three", "2027-01-17", "open");
    eight[3] = month_kit_make("e4", "Four", "2027-01-18", "sold_out");
    eight[4] = month_kit_make("e5", "Five", "2027-01-19", "open");
    eight[5] = month_kit_make("e6", "Six", "2027-01-20", "open");
    eight[6] = month_kit_make("e7", "Seven", "2027-01-21", "open");
    eight[7] = month_kit_make("e8", "Eight", "2027-01-22", "open");
    month_kit_rows empty = {0};
    month_kit_rows coming = {.rows = eight, .count = 8};
    CHECK(test, month_kit_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "7");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "0");
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 8);
    coming.count = 1;
    CHECK(test, month_kit_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "0");
    coming.count = 0;
    CHECK(test, month_kit_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "0");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "0");
}

static void t_a_cancelled_night_or_a_draft_is_shown_but_not_counted(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    month_kit_row rows[4] = {
        month_kit_make("e1", "Open", "2027-01-16", "open"),
        month_kit_make("e2", "Cancel", "2027-01-17", "cancelled"),
        month_kit_make("e3", "Draft", "2027-01-18", "draft"),
        month_kit_make("e4", "Hidden", "2027-01-19", "hidden"),
    };
    month_kit_rows empty = {0};
    month_kit_rows coming = {.rows = rows, .count = 4};
    CHECK(test, month_kit_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "0");
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 4);
    CHECK_EQ_STR(test, month_kit_seen.entries[1].state, "cancelled");
    CHECK_EQ_STR(test, month_kit_seen.entries[2].state, "draft");
    CHECK_EQ_STR(test, month_kit_seen.entries[3].state, "hidden");
}

static void t_before_seven_in_the_morning_it_is_still_yesterday(ctest_t *test) {
    month_kit_rows empty = {0};
    CHECK(test, month_kit_run_both(&empty, &empty, month_kit_utc("2027-01-17", 6, 59)));
    CHECK_EQ_STR(test, month_kit_seen.today, "2027-01-16");
    CHECK_EQ_STR(test, month_kit_seen.chosen, "2027-01-16");
    CHECK(test, month_kit_run_both(&empty, &empty, month_kit_utc("2027-01-17", 7, 0)));
    CHECK_EQ_STR(test, month_kit_seen.today, "2027-01-17");
    CHECK_EQ_STR(test, month_kit_seen.chosen, "2027-01-17");
}

static void t_an_event_in_both_reads_stands_once(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    month_kit_row coming_rows[1] = {month_kit_make("same", "From Coming", "2027-01-16", "open")};
    month_kit_row past_rows[1] = {month_kit_make("same", "From Past", "2027-01-16", "completed")};
    month_kit_rows coming = {.rows = coming_rows, .count = 1};
    month_kit_rows past = {.rows = past_rows, .count = 1};
    CHECK(test, month_kit_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 1);
    CHECK_EQ_STR(test, month_kit_seen.entries[0].title, "From Coming");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].state, "open");
}

static void t_the_past_stands_oldest_first(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    month_kit_row past_rows[3] = {
        month_kit_make("p3", "Third", "2027-01-14", "completed"),
        month_kit_make("p2", "Second", "2027-01-12", "completed"),
        month_kit_make("p1", "First", "2027-01-10", "completed"),
    };
    month_kit_row coming_rows[2] = {
        month_kit_make("c1", "Fourth", "2027-01-16", "open"),
        month_kit_make("c2", "Fifth", "2027-01-20", "open"),
    };
    month_kit_rows coming = {.rows = coming_rows, .count = 2};
    month_kit_rows past = {.rows = past_rows, .count = 3};
    CHECK(test, month_kit_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 5);
    CHECK_EQ_STR(test, month_kit_seen.entries[0].day, "2027-01-10");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].day, "2027-01-12");
    CHECK_EQ_STR(test, month_kit_seen.entries[2].day, "2027-01-14");
    CHECK_EQ_STR(test, month_kit_seen.entries[3].day, "2027-01-16");
    CHECK_EQ_STR(test, month_kit_seen.entries[4].day, "2027-01-20");
    for (uint32_t index = 1; index < month_kit_seen.entry_count; index++) {
        CHECK(test, strcmp(month_kit_seen.entries[index - 1u].day, month_kit_seen.entries[index].day) <= 0);
    }
}

static void t_the_chosen_day_is_the_next_night_that_takes_place(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    month_kit_row rows[2] = {
        month_kit_make("c1", "Off", "2027-01-21", "cancelled"),
        month_kit_make("c2", "On", "2027-01-22", "open"),
    };
    month_kit_rows empty = {0};
    month_kit_rows coming = {.rows = rows, .count = 2};
    CHECK(test, month_kit_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, month_kit_seen.chosen, "2027-01-22");
    coming.count = 1;
    CHECK(test, month_kit_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, month_kit_seen.chosen, "2027-01-16");
}

static void t_a_failed_read_is_not_known_and_never_nothing(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    month_kit_row past_rows[1] = {month_kit_make("p1", "Older", "2027-01-10", "completed")};
    month_kit_row coming_rows[1] = {month_kit_make("c1", "Next", "2027-01-20", "open")};
    month_kit_rows coming = {.rows = coming_rows, .count = 1};
    month_kit_rows past = {.rows = past_rows, .count = 1};
    month_kit_ask ask = {.coming = &coming, .past = &past, .now_utc = now, .coming_state = MONTH_FAILED, .past_state = MONTH_READ};
    CHECK(test, month_kit_run(&ask));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "");
    CHECK_EQ_STR(test, month_kit_seen.chosen, "2027-01-16");
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 1);
    CHECK_EQ_STR(test, month_kit_seen.past, "whole");
    ask = (month_kit_ask){.coming = &coming, .past = &past, .now_utc = now, .coming_state = MONTH_READ, .past_state = MONTH_FAILED};
    CHECK(test, month_kit_run(&ask));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "0");
    CHECK_EQ_STR(test, month_kit_seen.past, "unread");
    ask = (month_kit_ask){.coming = &coming, .past = &past, .now_utc = now, .coming_state = MONTH_FAILED, .past_state = MONTH_FAILED};
    CHECK(test, month_kit_run(&ask));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "");
    CHECK_EQ_STR(test, month_kit_seen.past, "unread");
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 0);
}

static void t_more_than_were_read_is_a_fact(ctest_t *test) {
    static month_kit_row rows[40];
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    int32_t start = month_kit_day("2027-01-16");
    for (uint32_t index = 0; index < 40; index++) {
        rows[index] = month_kit_make(month_kit_numbered("ev", index + 1u), "Night", month_kit_iso(start + (int32_t)index), "open");
    }
    month_kit_rows coming = {.rows = rows, .count = 40, .rest = 3};
    month_kit_rows empty = {0};
    CHECK(test, month_kit_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "40");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "1");
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 40);
}

static void t_a_read_that_was_cut_before_it_came_here_is_said(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-15", 19, 20);
    month_kit_row row = month_kit_make("ev1", "Night", "2027-01-16", "open");
    month_kit_rows coming = {.rows = &row, .count = 1};
    month_kit_rows past = {0};
    month_kit_ask ask = {.coming = &coming, .past = &past, .now_utc = now, .coming_state = MONTH_READ, .past_state = MONTH_READ, .coming_cut = true};
    CHECK(test, month_kit_run(&ask));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "1");
    CHECK_EQ_STR(test, month_kit_seen.past, "whole");
    ask.coming_cut = false;
    ask.past_cut = true;
    CHECK(test, month_kit_run(&ask));
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "0");
    CHECK_EQ_STR(test, month_kit_seen.past, "cut");
}

static void test_fill_long_title(char out[200]) {
    size_t pos = 0;
    while (pos + 2u < 199u) {
        out[pos++] = (char)0xC3;
        out[pos++] = (char)0xA9;
    }
    out[pos++] = 'X';
    out[pos] = '\0';
}

static void t_sixty_entries_fit_the_page(ctest_t *test) {
    static month_kit_row coming_rows[40];
    static month_kit_row past_rows[20];
    static char long_title[200];
    test_fill_long_title(long_title);
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    int32_t start = month_kit_day("2027-01-16");
    for (uint32_t index = 0; index < 60; index++) {
        int32_t day = index < 20 ? start - 20 + (int32_t)index : start + (int32_t)(index - 20);
        month_kit_row item = month_kit_make(month_kit_numbered("lg", index + 1u), long_title, month_kit_iso(day), "open");
        if (index < 20) past_rows[19u - index] = item;
        else coming_rows[index - 20u] = item;
    }
    month_kit_rows coming = {.rows = coming_rows, .count = 40};
    month_kit_rows past = {.rows = past_rows, .count = 20};
    CHECK(test, month_kit_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 60);
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "40");
    CHECK_EQ_STR(test, month_kit_seen.coming_cut, "0");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].title, long_title);
    CHECK_EQ_STR(test, month_kit_seen.entries[59].title, long_title);
}

static void t_the_clock_change_keeps_the_day(ctest_t *test) {
    month_kit_rows empty = {0};
    CHECK(test, month_kit_run_both(&empty, &empty, month_kit_utc("2027-03-28", 6, 59)));
    CHECK_EQ_STR(test, month_kit_seen.today, "2027-03-27");
    CHECK(test, month_kit_run_both(&empty, &empty, month_kit_utc("2027-03-28", 7, 0)));
    CHECK_EQ_STR(test, month_kit_seen.today, "2027-03-28");
    CHECK(test, month_kit_run_both(&empty, &empty, month_kit_utc("2027-10-31", 6, 59)));
    CHECK_EQ_STR(test, month_kit_seen.today, "2027-10-30");
    CHECK(test, month_kit_run_both(&empty, &empty, month_kit_utc("2027-10-31", 7, 0)));
    CHECK_EQ_STR(test, month_kit_seen.today, "2027-10-31");
}

static void t_rows_that_cannot_be_placed_are_left_out(ctest_t *test) {
    int64_t now = month_kit_utc("2027-01-16", 19, 20);
    month_kit_row rows[5] = {
        month_kit_make("", "NoId", "2027-01-16", "open"),
        month_kit_make("e2", "", "2027-01-16", "open"),
        month_kit_make("e3", "NoLink", "2027-01-16", "open"),
        month_kit_make("e4", "BadDay", "2027-01-16", "open"),
        month_kit_make("e5", "Running", "2027-01-16", "open"),
    };
    rows[2].link = "";
    rows[3].day = WORDS_LAST_DAY + 1;
    month_kit_rows coming = {.rows = rows, .count = 5};
    month_kit_rows empty = {0};
    CHECK(test, month_kit_run_both(&coming, &empty, now));
    CHECK_EQ_U64(test, month_kit_seen.entry_count, 2);
    CHECK_EQ_STR(test, month_kit_seen.coming_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].event, "e2");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].title, "");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].event, "e5");
}

CTEST_SUITE("month",
            {"table_is_sound_and_all_facts", t_table_is_sound_and_all_facts},
            {"the_count_is_of_nights_not_events", t_the_count_is_of_nights_not_events},
            {"a_cancelled_night_or_a_draft_is_shown_but_not_counted", t_a_cancelled_night_or_a_draft_is_shown_but_not_counted},
            {"before_seven_in_the_morning_it_is_still_yesterday", t_before_seven_in_the_morning_it_is_still_yesterday},
            {"an_event_in_both_reads_stands_once", t_an_event_in_both_reads_stands_once},
            {"a_read_that_was_cut_before_it_came_here_is_said", t_a_read_that_was_cut_before_it_came_here_is_said},
            {"the_past_stands_oldest_first", t_the_past_stands_oldest_first},
            {"the_chosen_day_is_the_next_night_that_takes_place", t_the_chosen_day_is_the_next_night_that_takes_place},
            {"a_failed_read_is_not_known_and_never_nothing", t_a_failed_read_is_not_known_and_never_nothing},
            {"more_than_were_read_is_a_fact", t_more_than_were_read_is_a_fact},
            {"sixty_entries_fit_the_page", t_sixty_entries_fit_the_page},
            {"the_clock_change_keeps_the_day", t_the_clock_change_keeps_the_day},
            {"rows_that_cannot_be_placed_are_left_out", t_rows_that_cannot_be_placed_are_left_out})
