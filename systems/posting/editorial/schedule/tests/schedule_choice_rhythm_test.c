#include "ctest/ctest.h"
#include "systems/posting/editorial/schedule/tests/schedule_choice_bench.h"

static const rules_cadence_set WHEN_DAY_BEFORE = {.lead_s = 86400, .max_per_day = 1,
                                                  .channel = SCHEDULE_CHOICE_BENCH_CHANNEL, .pref_hour = 18};

static void open_with_rhythm(ctest_t *test) {
    schedule_choice_bench_open();
    CHECK(test, schedule_choice_bench_rhythm(&WHEN_DAY_BEFORE));
}

static void add_taken_day(ctest_t *test, uint8_t tag, uint8_t day) {
    schedule_choice_bench_post post = {.due_utc = schedule_choice_bench_utc(2026, 6, day, 1500u), .post_tag = tag,
                                    .event_tag = tag, .channel = SCHEDULE_CHOICE_BENCH_CHANNEL,
                                    .state = EDITORIAL_POST_SCHEDULED_STATE};
    CHECK(test, schedule_choice_bench_add_post(&post));
}

static void t_rhythm_gives_the_day_before_at_the_hour(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 6, 11, 1500u));
}

static void t_taken_day_moves_to_the_day_before(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    add_taken_day(test, 2u, 11u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 6, 10, 1500u));
}

static void t_no_free_day_asks_for_a_time(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    add_taken_day(test, 2u, 11u);
    add_taken_day(test, 3u, 10u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_NO_TIME_LEFT);
    CHECK_EQ_U64(test, answer.now_works, 0);
    CHECK_EQ_U64(test, answer.has_next, 1);
    CHECK_EQ_I64(test, answer.next.utc, schedule_choice_bench_utc(2026, 6, 12, 1500u));
    add_taken_day(test, 4u, 12u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_NO_TIME_LEFT);
    CHECK_EQ_U64(test, answer.has_next, 0);
}

static void t_quiet_day_moves_to_the_day_before(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    CHECK(test, schedule_choice_bench_quiet_date(2026, 6, 11));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 6, 10, 1500u));
}

static void t_late_approval_is_never_sent_by_the_rhythm(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 6, 11, 1600u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_NO_TIME_LEFT);
    CHECK_EQ_I64(test, answer.due.utc, 0);
    CHECK_EQ_U64(test, answer.now_works, 1);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 6, 11, 1600u));
}

static void t_event_before_the_hour_has_no_time(ctest_t *test) {
    rules_cadence_set rhythm = WHEN_DAY_BEFORE;
    posting_when_answer answer;
    schedule_choice_bench_open();
    rhythm.lead_s = 0u;
    CHECK(test, schedule_choice_bench_rhythm(&rhythm));
    schedule_choice_bench_entry()->event_start_utc = schedule_choice_bench_utc(2026, 6, 10, 1400u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_NO_TIME_LEFT);
    CHECK_EQ_U64(test, answer.has_next, 0);
    CHECK_EQ_U64(test, answer.now_works, 1);
}

static void t_started_event_has_no_time(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 6, 12, 1901u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_AFTER_START);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_AFTER_START);
    CHECK_EQ_U64(test, answer.has_next, 0);
    CHECK_EQ_U64(test, answer.now_works, 0);
}

static void t_no_rhythm_asks_for_a_time(ctest_t *test) {
    posting_when_answer answer;
    schedule_choice_bench_open();
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_NO_RHYTHM);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-11 20:15");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
}

static void t_rhythm_on_both_clock_changes(ctest_t *test) {
    rules_cadence_set rhythm = WHEN_DAY_BEFORE;
    posting_when_answer answer;
    schedule_choice_bench_open();
    rhythm.pref_hour = 3u;
    rhythm.pref_minute = 30u;
    CHECK(test, schedule_choice_bench_rhythm(&rhythm));
    schedule_choice_bench_entry()->event_start_utc = schedule_choice_bench_utc(2026, 3, 30, 1800u);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 3, 27, 900u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 3, 29, 130u));
    schedule_choice_bench_entry()->event_start_utc = schedule_choice_bench_utc(2026, 10, 26, 1800u);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 10, 23, 900u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 10, 25, 30u));
}

CTEST_SUITE("schedule_choice_rhythm",
            {"rhythm_gives_the_day_before_at_the_hour", t_rhythm_gives_the_day_before_at_the_hour},
            {"taken_day_moves_to_the_day_before", t_taken_day_moves_to_the_day_before},
            {"no_free_day_asks_for_a_time", t_no_free_day_asks_for_a_time},
            {"quiet_day_moves_to_the_day_before", t_quiet_day_moves_to_the_day_before},
            {"late_approval_is_never_sent_by_the_rhythm", t_late_approval_is_never_sent_by_the_rhythm},
            {"event_before_the_hour_has_no_time", t_event_before_the_hour_has_no_time},
            {"started_event_has_no_time", t_started_event_has_no_time},
            {"no_rhythm_asks_for_a_time", t_no_rhythm_asks_for_a_time},
            {"rhythm_on_both_clock_changes", t_rhythm_on_both_clock_changes})
