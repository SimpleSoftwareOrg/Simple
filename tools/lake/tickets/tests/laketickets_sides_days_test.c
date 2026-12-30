#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/lake/tickets/tests/laketickets_sides_kit.h"

static laketickets_days days_state;
static char day_out[256];

static const char *const sample_lines[] = {
    "2026-12-01\tamber\t3\t0\tbirch\t1\t0",
    "2026-12-02\tamber\t3\t0",
    "2026-12-03\tamber\t4\t0\tbirch\t1\t0",
    "2026-12-05\tamber\t4\t0\tbirch\t1\t2",
    "2026-12-06\tamber\t4\t0\tbirch\t1\t0",
    "2026-12-07\tamber\t0\t0\tbirch\t1\t0",
    "2026-12-08\tamber\t4\t0",
    "2026-12-08\tamber\t4\t1",
    "2026-12-08\tamber\t4\t0",
    "2026-12-09\tamber\t4\t0",
};

static int32_t parse_day(const char *text) {
    int32_t day = 0;
    (void)eutime_day_from_text(core_str_from_cstr(text), &day);
    return day;
}

static void feed_lines(uint32_t count) {
    memset(&days_state, 0, sizeof days_state);
    for (uint32_t index = 0; index < count; index++) {
        (void)laketickets_days_line(&days_state, core_str_from_cstr(sample_lines[index]));
    }
}

static void t_a_missing_day_breaks_the_row_of_equal_days(ctest_t *test) {
    feed_lines(3);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-03")), 3);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-04")), 3);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-05")), 0);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 1, parse_day("2026-12-03")), 1);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 1, parse_day("2026-12-04")), 1);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 1, parse_day("2026-12-05")), 0);
    feed_lines(4);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-05")), 1);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 1, parse_day("2026-12-05")), 0);
    feed_lines(5);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-06")), 2);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 1, parse_day("2026-12-06")), 1);
}

static void t_a_day_with_zero_tickets_breaks_the_row(ctest_t *test) {
    feed_lines(6);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-07")), 0);
    feed_lines(7);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-08")), 1);
}

static void t_a_day_with_one_bad_comparison_is_not_equal(ctest_t *test) {
    feed_lines(8);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-08")), 0);
    CHECK(test, !days_state.runs[0].is_good);
    feed_lines(9);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-08")), 0);
    CHECK(test, !days_state.runs[0].is_good);
    feed_lines(10);
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-09")), 1);
    CHECK(test, days_state.runs[0].is_good);
}

static void t_the_book_is_read_strictly(ctest_t *test) {
    static const char *const bad_lines[] = {
        "2026-12-01",
        "2026-12-01\tamber\t3",
        "2026-12-01\tamber\t3\t0\t",
        "2026-02-30\tamber\t3\t0",
        "2026-12-01\tamber\t-1\t0",
        "2026-12-01\tamber\t4294967296\t0",
    };
    char line[64];
    memset(&days_state, 0, sizeof days_state);
    CHECK(test, laketickets_days_line(&days_state, core_str_from_cstr(sample_lines[1])));
    CHECK(test, !laketickets_days_line(&days_state, core_str_from_cstr(sample_lines[0])));
    for (uint32_t index = 0; index < sizeof bad_lines / sizeof bad_lines[0]; index++) {
        memset(&days_state, 0, sizeof days_state);
        CHECK(test, !laketickets_days_line(&days_state, core_str_from_cstr(bad_lines[index])));
    }
    memset(&days_state, 0, sizeof days_state);
    for (uint32_t index = 0; index < 64; index++) {
        int wrote = snprintf(line, sizeof line, "2026-12-01\tp%02u\t1\t0", (unsigned)index);
        CHECK(test, wrote > 0 && laketickets_days_line(&days_state, (core_str_t){line, (size_t)wrote}));
    }
    CHECK(test, !laketickets_days_line(&days_state, core_str_from_cstr("2026-12-01\tp64\t1\t0")));
}

static void add_kind_tickets(void) {
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_titled(2, "new", laketickets_kit_work);
    laketickets_kit_ticket(3, "OPEN", laketickets_kit_work);
    laketickets_kit_titled(4, "new", laketickets_kit_work);
    laketickets_kit_ticket(5, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(7, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(8, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(9, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(10, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(11, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(12, "CLOSED", "");
}

static void add_kind_items(void) {
    laketickets_sides_kit_face usual = laketickets_sides_kit_usual;
    laketickets_sides_kit_face changed = usual;
    laketickets_sides_kit_item(1, 101, &usual, &usual);
    laketickets_sides_kit_item(2, 102, &usual, &usual);
    changed.title = "x";
    laketickets_sides_kit_item(3, 103, &changed, &usual);
    laketickets_sides_kit_item(4, 104, &changed, &usual);
    laketickets_sides_kit_item(6, 106, &usual, &usual);
    changed = usual;
    changed.body = "words";
    laketickets_sides_kit_item(7, 107, &changed, &usual);
    changed = usual;
    changed.parent = "amber#1";
    laketickets_sides_kit_item(8, 108, &changed, &usual);
    changed = usual;
    changed.waits = "amber#1";
    laketickets_sides_kit_item(9, 109, &changed, &usual);
    changed = usual;
    changed.open = 0;
    changed.ticked = 1;
    laketickets_sides_kit_item(10, 110, &changed, &usual);
    changed = usual;
    changed.state = "closed";
    laketickets_sides_kit_item(11, 111, &changed, &usual);
    laketickets_sides_kit_item(12, 112, &usual, &usual);
    laketickets_sides_kit_item(0, 113, &usual, NULL);
}

static void t_the_line_of_a_day(ctest_t *test) {
    core_buf_t out;
    core_str_t line;
    laketickets_sides_kit_begin();
    add_kind_tickets();
    add_kind_items();
    (void)laketickets_sides_kit_said();
    (void)core_buf_init(&out, day_out, sizeof day_out);
    CHECK(test, laketickets_put_day(laketickets_sides_kit_sides(), &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "2026-12-25\tamber\t13\t12\n");
    line = core_buf_str(&out);
    line.len--;
    memset(&days_state, 0, sizeof days_state);
    CHECK(test, laketickets_days_line(&days_state, line));
    CHECK_EQ_U64(test, laketickets_days_equal(&days_state, 0, parse_day("2026-12-25")), 0);
}

CTEST_SUITE("laketickets_sides_days",
            {"a_missing_day_breaks_the_row_of_equal_days", t_a_missing_day_breaks_the_row_of_equal_days},
            {"a_day_with_zero_tickets_breaks_the_row", t_a_day_with_zero_tickets_breaks_the_row},
            {"a_day_with_one_bad_comparison_is_not_equal", t_a_day_with_one_bad_comparison_is_not_equal},
            {"the_book_is_read_strictly", t_the_book_is_read_strictly},
            {"the_line_of_a_day", t_the_line_of_a_day})
