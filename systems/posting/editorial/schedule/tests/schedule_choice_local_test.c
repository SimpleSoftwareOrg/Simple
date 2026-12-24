#include "ctest/ctest.h"
#include "systems/posting/editorial/schedule/tests/schedule_choice_bench.h"

static const rules_cadence_set WHEN_LOCAL_DAILY = {.lead_s = 86400, .max_per_day = 1,
                                                   .channel = SCHEDULE_CHOICE_BENCH_CHANNEL, .pref_hour = 18};

static void open_with_rhythm(ctest_t *test) {
    schedule_choice_bench_open();
    CHECK(test, schedule_choice_bench_rhythm(&WHEN_LOCAL_DAILY));
}

static void t_only_a_real_date_is_taken(ctest_t *test) {
    static const char *const BAD[] = {"2026-02-29 18:00", "2026-13-01 18:00", "2026-00-10 18:00", "2026-06-31 18:00",
                                      "2026-06-00 18:00", "1969-12-31 18:00", "2200-01-01 18:00", "tomorrow"};
    posting_when_answer answer;
    open_with_rhythm(test);
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, BAD[index]);
        CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_BAD_TEXT);
    }
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2028-02-29 23:59");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_AFTER_START);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2028, 2, 29, 2159u));
}

static void t_local_time_is_the_venue_time(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-11 20:15");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 6, 11, 1715u));
}

static void t_skipped_hour_names_both_choices(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    schedule_choice_bench_entry()->event_start_utc = schedule_choice_bench_utc(2026, 3, 30, 1800u);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 3, 27, 900u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-03-29 03:30");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_SKIPPED_HOUR);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 3, 29, 30u));
    CHECK_EQ_I64(test, answer.other.utc, schedule_choice_bench_utc(2026, 3, 29, 130u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-03-29 02:59");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 3, 29, 59u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-03-29 04:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 3, 29, 100u));
}

static void t_double_hour_names_both_choices(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    schedule_choice_bench_entry()->event_start_utc = schedule_choice_bench_utc(2026, 10, 26, 1800u);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 10, 23, 900u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-10-25 03:30");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_DOUBLE_HOUR);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 10, 25, 30u));
    CHECK_EQ_I64(test, answer.other.utc, schedule_choice_bench_utc(2026, 10, 25, 130u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-10-25 04:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 10, 25, 200u));
}

static void t_double_hour_that_is_over_is_past(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    schedule_choice_bench_entry()->event_start_utc = schedule_choice_bench_utc(2026, 10, 26, 1800u);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 10, 25, 900u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-10-25 03:30");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_PAST);
}

static void t_past_and_after_the_start_are_refused(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-10 11:59");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_PAST);
    CHECK_EQ_U64(test, answer.now_works, 1);
    CHECK_EQ_U64(test, answer.has_next, 1);
    CHECK_EQ_I64(test, answer.next.utc, schedule_choice_bench_utc(2026, 6, 10, 1500u));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-10 12:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-12 22:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-12 22:01");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_AFTER_START);
    CHECK_EQ_I64(test, answer.next.utc, schedule_choice_bench_utc(2026, 6, 12, 1500u));
}

static void t_quiet_day_ends_at_local_midnight(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    CHECK(test, schedule_choice_bench_quiet_date(2026, 6, 11));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-10 23:59");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-11 00:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_QUIET_DAY);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-11 23:59");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_QUIET_DAY);
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_LOCAL, "2026-06-12 00:00");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_OK);
    CHECK_EQ_I64(test, answer.due.utc, schedule_choice_bench_utc(2026, 6, 11, 2100u));
}

static void t_quiet_weekday_refuses_now(ctest_t *test) {
    rules_cadence_set rhythm = WHEN_LOCAL_DAILY;
    posting_when_answer answer;
    schedule_choice_bench_open();
    rhythm.quiet_weekdays = 1u << 2;
    CHECK(test, schedule_choice_bench_rhythm(&rhythm));
    answer = schedule_choice_bench_choose(POSTING_WHEN_FORM_NOW, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_QUIET_DAY);
    CHECK_EQ_U64(test, answer.now_works, 0);
    CHECK_EQ_I64(test, answer.next.utc, schedule_choice_bench_utc(2026, 6, 11, 1500u));
}

static void t_no_zone_and_no_clock_are_refused(ctest_t *test) {
    static const uint8_t FORMS[] = {POSTING_WHEN_FORM_RHYTHM, POSTING_WHEN_FORM_LOCAL, POSTING_WHEN_FORM_NOW};
    posting_when_answer answer;
    for (size_t index = 0; index < sizeof FORMS / sizeof FORMS[0]; index++) {
        open_with_rhythm(test);
        schedule_choice_bench_forget_now();
        answer = schedule_choice_bench_choose(FORMS[index], "2026-06-11 20:15");
        CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_NO_CLOCK);
        schedule_choice_bench_rules()->zone_set = 0u;
        answer = schedule_choice_bench_choose(FORMS[index], "2026-06-11 20:15");
        CHECK_EQ_U64(test, answer.outcome, POSTING_WHEN_NO_ZONE);
    }
}

static void t_a_day_number_is_a_date(ctest_t *test) {
    const posting_when_moment day = schedule_choice_day(20832);
    const posting_when_moment none = schedule_choice_day(0);
    CHECK_EQ_U64(test, day.year, 2027);
    CHECK_EQ_U64(test, day.month, 1);
    CHECK_EQ_U64(test, day.day, 14);
    CHECK_EQ_U64(test, day.weekday, 3);
    CHECK_EQ_U64(test, none.year, 0);
    CHECK_EQ_U64(test, none.day, 0);
}

CTEST_SUITE("schedule_choice_local",
            {"a_day_number_is_a_date", t_a_day_number_is_a_date},
            {"only_a_real_date_is_taken", t_only_a_real_date_is_taken},
            {"local_time_is_the_venue_time", t_local_time_is_the_venue_time},
            {"skipped_hour_names_both_choices", t_skipped_hour_names_both_choices},
            {"double_hour_names_both_choices", t_double_hour_names_both_choices},
            {"double_hour_that_is_over_is_past", t_double_hour_that_is_over_is_past},
            {"past_and_after_the_start_are_refused", t_past_and_after_the_start_are_refused},
            {"quiet_day_ends_at_local_midnight", t_quiet_day_ends_at_local_midnight},
            {"quiet_weekday_refuses_now", t_quiet_weekday_refuses_now},
            {"no_zone_and_no_clock_are_refused", t_no_zone_and_no_clock_are_refused})
