#include "apps/club/face/month/tests/month_kit.h"
#include "ctest/ctest.h"

static bool needs_run(const month_kit_rows *coming, const month_kit_rows *due, uint8_t due_state, int64_t now_utc) {
    static const month_kit_rows nothing = {0};
    month_kit_ask ask = {.coming = coming, .past = &nothing, .due = due, .now_utc = now_utc,
                         .coming_state = MONTH_READ, .past_state = MONTH_READ, .due_state = due_state};
    return month_kit_run(&ask);
}

static void needs_check_december_later(ctest_t *test) {
    CHECK_EQ_U64(test, month_kit_seen.later_count, 4);
    CHECK_EQ_STR(test, month_kit_seen.later[0].due, "1");
    CHECK_EQ_STR(test, month_kit_seen.later[1].due, "0");
    CHECK_EQ_STR(test, month_kit_seen.later[2].due, "1");
    CHECK_EQ_STR(test, month_kit_seen.later[3].due, "0");
}

static void t_marks_december_and_the_later_nights_with_count(ctest_t *test) {
    int64_t now = month_kit_utc("2026-12-28", 18, 0);
    static month_kit_row coming_rows[6];
    static const char *const names[6] = {"e30", "e31", "e02", "e03", "e04a", "e04b"};
    static const char *const days[6] = {"2026-12-30", "2026-12-31", "2027-01-02", "2027-01-03", "2027-01-04", "2027-01-04"};
    for (uint32_t index = 0; index < 6u; index++) {
        coming_rows[index] = month_kit_make(names[index], "Night", days[index], index == 3u ? "draft" : "open");
    }
    month_kit_row due_rows[3] = {coming_rows[1], coming_rows[2], coming_rows[4]};
    month_kit_rows coming = {.rows = coming_rows, .count = 6};
    month_kit_rows due = {.rows = due_rows, .count = 3};
    CHECK(test, needs_run(&coming, &due, MONTH_READ, now));
    CHECK_EQ_STR(test, month_kit_seen.due_count, "3");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].due, "0");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].due, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[2].due, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[3].due, "0");
    CHECK_EQ_STR(test, month_kit_seen.entries[4].due, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[5].due, "0");
    needs_check_december_later(test);
}

static void t_two_events_of_one_night_count_once(ctest_t *test) {
    int64_t now = month_kit_utc("2026-12-28", 18, 0);
    month_kit_row coming_rows[2] = {
        month_kit_make("s1", "Night", "2026-12-30", "sold_out"),
        month_kit_make("s2", "Night", "2026-12-30", "open"),
    };
    month_kit_row due_rows[2] = {month_kit_make("s1", "", "2026-12-30", ""), month_kit_make("s2", "", "2026-12-30", "")};
    month_kit_rows coming = {.rows = coming_rows, .count = 2};
    month_kit_rows due = {.rows = due_rows, .count = 2};
    CHECK(test, needs_run(&coming, &due, MONTH_READ, now));
    CHECK_EQ_STR(test, month_kit_seen.due_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].due, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].due, "1");
}

static void t_unasked_or_failed_due_is_not_known_and_empty_is_nothing(ctest_t *test) {
    int64_t now = month_kit_utc("2026-12-28", 18, 0);
    month_kit_row coming_rows[1] = {month_kit_make("s1", "Night", "2026-12-30", "sold_out")};
    month_kit_row due_rows[1] = {month_kit_make("s1", "", "2026-12-30", "")};
    month_kit_rows coming = {.rows = coming_rows, .count = 1};
    month_kit_rows due = {.rows = due_rows, .count = 1};
    month_kit_rows empty_due = {0};
    CHECK(test, needs_run(&coming, &due, MONTH_NOT_ASKED, now));
    CHECK_EQ_STR(test, month_kit_seen.due_count, "");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].due, "0");
    CHECK(test, needs_run(&coming, &due, MONTH_FAILED, now));
    CHECK_EQ_STR(test, month_kit_seen.due_count, "");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].due, "0");
    CHECK(test, needs_run(&coming, &empty_due, MONTH_READ, now));
    CHECK_EQ_STR(test, month_kit_seen.due_count, "0");
}

static void t_hostile_same_id_and_forty_marked_nights(ctest_t *test) {
    static month_kit_row coming_rows[40];
    static month_kit_row due_rows[40];
    int64_t now = month_kit_utc("2026-12-28", 18, 0);
    int32_t start = month_kit_day("2026-12-28");
    for (uint32_t index = 0; index < 40u; index++) {
        const char *event = month_kit_numbered("ev", index + 1u);
        coming_rows[index] = month_kit_make(event, "Night", month_kit_iso(start + (int32_t)index), "open");
        due_rows[index] = (month_kit_row){.event = "ev1", .title = "", .state = "", .link = "", .day = start};
    }
    month_kit_rows coming = {.rows = coming_rows, .count = 40};
    month_kit_rows due = {.rows = due_rows, .count = 40};
    CHECK(test, needs_run(&coming, &due, MONTH_READ, now));
    CHECK_EQ_STR(test, month_kit_seen.due_count, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[0].due, "1");
    CHECK_EQ_STR(test, month_kit_seen.entries[1].due, "0");
    for (uint32_t index = 0; index < 40u; index++) {
        due_rows[index] = coming_rows[index];
    }
    CHECK(test, needs_run(&coming, &due, MONTH_READ, now));
    CHECK_EQ_STR(test, month_kit_seen.due_count, "40");
    CHECK_EQ_STR(test, month_kit_seen.entries[39].due, "1");
}

CTEST_SUITE("month_needs",
            {"marks_december_and_the_later_nights_with_count", t_marks_december_and_the_later_nights_with_count},
            {"two_events_of_one_night_count_once", t_two_events_of_one_night_count_once},
            {"unasked_or_failed_due_is_not_known_and_empty_is_nothing", t_unasked_or_failed_due_is_not_known_and_empty_is_nothing},
            {"hostile_same_id_and_forty_marked_nights", t_hostile_same_id_and_forty_marked_nights})
