#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/schedule/tests/schedule_choice_bench.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const rules_cadence_set NOTICE_DAILY = {.lead_s = 86400, .max_per_day = 1, .channel = SCHEDULE_CHOICE_BENCH_CHANNEL,
                                               .pref_hour = 18};

static void notice_open(ctest_t *test, uint8_t day, uint16_t clock) {
    schedule_choice_bench_open();
    CHECK(test, schedule_choice_bench_rhythm(&NOTICE_DAILY));
    posting_approval_mark_no_event(schedule_choice_bench_entry()->event_id);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 6, day, clock));
}

static bool notice_fill(uint8_t day, uint8_t tag) {
    schedule_choice_bench_post sent = {.due_utc = schedule_choice_bench_utc(2026, 6, day, 700u), .serial = tag,
                                       .post_tag = tag, .event_tag = tag, .channel = SCHEDULE_CHOICE_BENCH_CHANNEL,
                                       .state = EDITORIAL_PUB_LIVE_STATE};
    return schedule_choice_bench_add_sent(&sent);
}

static void t_a_notice_goes_after_its_own_start(ctest_t *test) {
    posting_when_answer answer;
    notice_open(test, 12, 1901u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 6, 12, 1901u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-20 12:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 6, 20, 900u));
}

static void t_a_notice_planned_ahead_may_pass_its_start(ctest_t *test) {
    posting_when_answer answer;
    notice_open(test, 10, 900u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-13 09:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
}

static void t_a_full_day_is_refused_after_the_start_too(ctest_t *test) {
    posting_when_answer answer;
    notice_open(test, 14, 1000u);
    CHECK(test, notice_fill(14, 7u) && notice_fill(20, 8u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DAY_FULL);
    CHECK_EQ_U64(test, answer.has_next, 1);
    CHECK_EQ_I64(test, answer.next.utc, schedule_choice_bench_utc(2026, 6, 15, 1500u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-20 12:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DAY_FULL);
    CHECK_EQ_I64(test, answer.next.utc, schedule_choice_bench_utc(2026, 6, 21, 1500u));
}

static void t_a_full_day_far_ahead_is_refused_too(ctest_t *test) {
    schedule_choice_bench_post sent = {.due_utc = schedule_choice_bench_utc(2028, 2, 1, 700u), .serial = 9u, .post_tag = 9u,
                                       .event_tag = 9u, .channel = SCHEDULE_CHOICE_BENCH_CHANNEL,
                                       .state = EDITORIAL_PUB_LIVE_STATE};
    notice_open(test, 14, 1000u);
    CHECK(test, schedule_choice_bench_add_sent(&sent));
    CHECK_EQ_U64(test, schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2028-02-01 12:00").outcome,
                 POSTING_WHEN_DAY_FULL);
    CHECK_EQ_U64(test, schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2028-02-02 12:00").outcome, POSTING_WHEN_OK);
}

static void t_without_a_time_it_stays_refused(ctest_t *test) {
    posting_when_answer answer;
    notice_open(test, 14, 1000u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_AFTER_START);
    CHECK_EQ_U64(test, answer.has_next, 1);
    CHECK_EQ_I64(test, answer.next.utc, schedule_choice_bench_utc(2026, 6, 14, 1500u));
}

static void t_a_choice_of_two_hours_names_no_start(ctest_t *test) {
    posting_when_answer answer;
    notice_open(test, 14, 1000u);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-10-25 03:30");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DOUBLE_HOUR);
    CHECK(test, strstr(schedule_choice_bench_say(&answer, EDITORIAL_MODE_API), "for the later one") != NULL);
    CHECK(test, strstr(schedule_choice_bench_say(&answer, EDITORIAL_MODE_API), "after the start") == NULL);
}

static void t_an_event_whose_start_is_zero_is_no_notice(ctest_t *test) {
    schedule_choice_bench_open();
    CHECK(test, schedule_choice_bench_rhythm(&NOTICE_DAILY));
    schedule_choice_bench_entry()->event_start_utc = 0;
    CHECK_EQ_U64(test, schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "").outcome, POSTING_WHEN_AFTER_START);
    CHECK_EQ_U64(test, schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-20 12:00").outcome, POSTING_WHEN_AFTER_START);
    CHECK_EQ_I64(test, schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "").start.utc, 0);
}

CTEST_SUITE("schedule_choice_notice",
            {"an_event_whose_start_is_zero_is_no_notice", t_an_event_whose_start_is_zero_is_no_notice},
            {"a_choice_of_two_hours_names_no_start", t_a_choice_of_two_hours_names_no_start},
            {"a_notice_goes_after_its_own_start", t_a_notice_goes_after_its_own_start},
            {"a_notice_planned_ahead_may_pass_its_start", t_a_notice_planned_ahead_may_pass_its_start},
            {"a_full_day_is_refused_after_the_start_too", t_a_full_day_is_refused_after_the_start_too},
            {"a_full_day_far_ahead_is_refused_too", t_a_full_day_far_ahead_is_refused_too},
            {"without_a_time_it_stays_refused", t_without_a_time_it_stays_refused})
