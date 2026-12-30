#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/spanrows/tests/spanrows_kit.h"

static const uint64_t limit_hour = 3600000000u;
static const uint64_t limit_time = 9007199254740991u;

static void limit_ends(ctest_t *test, spanrows_unit unit, uint64_t from, uint64_t until) {
    CHECK_EQ_U64(test, spanrows_kit_rows.unit, unit);
    CHECK_EQ_U64(test, spanrows_kit_rows.from, from);
    CHECK_EQ_U64(test, spanrows_kit_rows.until, until);
}

static void t_a_night_keeps_its_time_of_day(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 22 * limit_hour + 500000, 30 * limit_hour + 1);
    (void)spanrows_kit_add(2, 1, 23 * limit_hour, 24 * limit_hour + 1999999);
    (void)spanrows_kit_add(3, 1, 24 * limit_hour + 2000000, 24 * limit_hour + 2400000);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    limit_ends(test, SPANROWS_SECONDS, 79200, 108001);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 3),
                 "0 1 79200-108000 28799500001 8 1 step\n1 2 82800-86401 3601999999 8 1 step\n1 3 86402-86402 400000 0 1 step");
}

static void t_ten_minutes_are_the_edge(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 7, 600000007);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    limit_ends(test, SPANROWS_MICROSECONDS, 0, 600000000);
    CHECK_EQ_STR(test, spanrows_kit_row(0), "0 1 0-600000000 600000000 8 1 step");
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 7, 600000008);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    limit_ends(test, SPANROWS_SECONDS, 0, 601);
    CHECK_EQ_STR(test, spanrows_kit_row(0), "0 1 0-600 600000001 8 1 step");
}

static void t_nothing_and_no_length(ctest_t *test) {
    spanrows_kit_clear();
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, 0);
    limit_ends(test, SPANROWS_MICROSECONDS, 0, 0);
    (void)spanrows_kit_add(1, 0, 7, 7);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, 1);
    limit_ends(test, SPANROWS_MICROSECONDS, 0, 0);
    CHECK_EQ_STR(test, spanrows_kit_row(0), "0 1 0-0 0 8 1 step");
}

static void limit_refused(ctest_t *test, uint64_t now_us, spanrows_rc status, uint32_t span) {
    static const spanrows nothing;
    spanrows_answer answer = spanrows_kit_look(now_us);
    CHECK_EQ_U64(test, answer.status, status);
    CHECK_EQ_U64(test, answer.span, span);
    CHECK(test, memcmp(&spanrows_kit_rows, &nothing, sizeof nothing) == 0);
}

static spanrows_span *limit_second(uint64_t key, uint64_t start, uint64_t end) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 5, 6);
    return spanrows_kit_add(key, 0, start, end);
}

static void t_each_refusal_names_its_span(ctest_t *test) {
    limit_second(0, 5, 6);
    limit_refused(test, 0, SPANROWS_NO_KEY, 1);
    limit_second(1, 5, 6);
    limit_refused(test, 0, SPANROWS_KEY_TWICE, 1);
    limit_second(2, 6, 5);
    limit_refused(test, 0, SPANROWS_BACKWARDS, 1);
    limit_second(2, limit_time, limit_time + 1);
    limit_refused(test, 0, SPANROWS_BAD_TIME, 1);
    limit_second(2, limit_time + 1, 0)->result = SPANROWS_RUNNING;
    limit_refused(test, 0, SPANROWS_BAD_TIME, 1);
    uint32_t wrong = SPANROWS_FAULT + 1;
    memcpy(&limit_second(2, 5, 6)->result, &wrong, sizeof wrong);
    limit_refused(test, 0, SPANROWS_BAD_RESULT, 1);
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 5, 6);
    limit_refused(test, limit_time + 1, SPANROWS_BAD_TIME, 1);
    for (uint64_t key = 2; key <= SPANROWS_SPANS_MAX + 1; key++) (void)spanrows_kit_add(key, 0, 5, 6);
    limit_refused(test, 0, SPANROWS_TOO_MANY, SPANROWS_SPANS_MAX + 1);
}

static void t_the_last_time_is_allowed(ctest_t *test) {
    limit_second(2, limit_time, limit_time);
    CHECK_EQ_U64(test, spanrows_kit_look(limit_time).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, 2);
}

static void t_eight_thousand_deep(ctest_t *test) {
    spanrows_kit_clear();
    for (uint64_t key = 1; key <= SPANROWS_SPANS_MAX; key++) (void)spanrows_kit_add(key, key - 1, key - 1, key);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, 1);
    CHECK_EQ_U64(test, spanrows_kit_rows.left_out, 0);
    CHECK_EQ_STR(test, spanrows_kit_row(0), "0 1 0-8192 8192 24 8192 8192 short steps, 8 ms");
}

static void t_a_sum_stops_at_the_largest_number(ctest_t *test) {
    spanrows_kit_clear();
    for (uint64_t key = 1; key <= 2050; key++) (void)spanrows_kit_add(key, 0, 0, limit_time);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, 2);
    CHECK_EQ_U64(test, spanrows_kit_rows.rows[1].spans, 2049);
    CHECK_EQ_U64(test, spanrows_kit_rows.rows[1].sum_us, UINT64_MAX);
}

static const char *limit_time_text(uint64_t time_us) {
    static char line[32];
    core_buf_t text;
    bool ready = core_buf_init(&text, line, sizeof line) && spanrows_time(time_us, &text);
    return ready ? core_buf_cstr(&text) : "no room";
}

static void t_times_are_cut_and_not_rounded(ctest_t *test) {
    CHECK_EQ_STR(test, limit_time_text(0), "0 \xC2\xB5s");
    CHECK_EQ_STR(test, limit_time_text(999), "999 \xC2\xB5s");
    CHECK_EQ_STR(test, limit_time_text(1000), "1 ms");
    CHECK_EQ_STR(test, limit_time_text(999999), "999 ms");
    CHECK_EQ_STR(test, limit_time_text(1000000), "1.00 s");
    CHECK_EQ_STR(test, limit_time_text(1109999), "1.10 s");
    CHECK_EQ_STR(test, limit_time_text(59999999), "59.99 s");
    CHECK_EQ_STR(test, limit_time_text(60000000), "1 min 0 s");
    CHECK_EQ_STR(test, limit_time_text(3599999999), "59 min 59 s");
    CHECK_EQ_STR(test, limit_time_text(3600000000), "1 h 0 min");
    CHECK_EQ_STR(test, limit_time_text(7800000000), "2 h 10 min");
}

static void t_words_without_room_say_so(ctest_t *test) {
    char line[4];
    core_buf_t text;
    spanrows_row row = {.name = core_str_from_cstr("step"), .spans = 1};
    CHECK(test, core_buf_init(&text, line, sizeof line) && !spanrows_words(&row, &text));
    row.marks = SPANROWS_JOINED;
    CHECK(test, core_buf_init(&text, line, sizeof line) && !spanrows_words(&row, &text));
}

CTEST_SUITE("spanrows_limit", {"a_night_keeps_its_time_of_day", t_a_night_keeps_its_time_of_day},
            {"ten_minutes_are_the_edge", t_ten_minutes_are_the_edge}, {"nothing_and_no_length", t_nothing_and_no_length},
            {"each_refusal_names_its_span", t_each_refusal_names_its_span}, {"the_last_time_is_allowed", t_the_last_time_is_allowed},
            {"eight_thousand_deep", t_eight_thousand_deep}, {"a_sum_stops_at_the_largest_number", t_a_sum_stops_at_the_largest_number},
            {"times_are_cut_and_not_rounded", t_times_are_cut_and_not_rounded}, {"words_without_room_say_so", t_words_without_room_say_so})
