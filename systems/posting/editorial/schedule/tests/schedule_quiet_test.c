#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

enum { QUIET_POST = 5, QUIET_CHANNEL = 3, QUIET_LIMIT_S = 21600, QUIET_LATER = 1000000, QUIET_DAY_S = 86400 };

static schedule_tick_result quiet_result;

static int32_t quiet_day_of(int64_t utc) {
    return rules_local_day(&sched_bench_rules()->zone, utc);
}

static void quiet_open(ctest_t *test) {
    CHECK(test, sched_bench_open() && sched_bench_approve(QUIET_POST, 1u, 7u));
    CHECK(test, sched_bench_schedule(QUIET_POST, 1u, QUIET_CHANNEL, SCHED_BENCH_START_UTC + 100));
}

static void quiet_make(ctest_t *test, int64_t utc, uint64_t seq) {
    const editorial_rule_quiet_date date = {.local_day = quiet_day_of(utc)};
    const ev_head head = {.len = sizeof date, .kind = EDITORIAL_RULE_QUIET_DATE_SET, .seq = seq};
    CHECK(test, rules_fold(sched_bench_rules(), &head, &date));
}

static void quiet_tick(ctest_t *test, uint32_t advance_s) {
    const schedule_sources sources = {.state = sched_bench_state(), .content = sched_bench_content(), .rules = sched_bench_rules()};
    clock_tick tick;
    ev_head head;
    sched_bench_advance_s(advance_s);
    head = sched_bench_tick_head(advance_s, &tick);
    CHECK(test, schedule_tick_with(&sources, &head, &tick, &quiet_result));
}

static void t_a_day_made_quiet_later_holds_until_the_limit(ctest_t *test) {
    quiet_open(test);
    quiet_make(test, SCHED_BENCH_START_UTC + 100, QUIET_LATER);
    quiet_tick(test, 100u + QUIET_LIMIT_S);
    CHECK_EQ_U64(test, quiet_result.due_count, 0);
    CHECK_EQ_U64(test, quiet_result.missed_count, 0);
    CHECK(test, quiet_result.is_held);
    quiet_tick(test, 1u);
    CHECK_EQ_U64(test, quiet_result.due_count, 0);
    CHECK_EQ_U64(test, quiet_result.missed_count, 1);
}

static void t_a_day_quiet_before_the_plan_does_not_hold(ctest_t *test) {
    quiet_open(test);
    quiet_make(test, SCHED_BENCH_START_UTC + 100, QUIET_LATER);
    CHECK(test, sched_bench_approve(QUIET_POST, 2u, 7u));
    CHECK(test, sched_bench_schedule(QUIET_POST, 2u, QUIET_CHANNEL, SCHED_BENCH_START_UTC + 100));
    sched_bench_state()->planned_at[0] = QUIET_LATER + 1;
    quiet_tick(test, 100u);
    CHECK_EQ_U64(test, quiet_result.due_count, 1);
}

static void t_the_day_of_the_sending_counts_too(ctest_t *test) {
    const int64_t next = (SCHED_BENCH_START_UTC / QUIET_DAY_S + 1) * QUIET_DAY_S;
    CHECK(test, sched_bench_open() && sched_bench_approve(QUIET_POST, 1u, 7u));
    CHECK(test, sched_bench_schedule(QUIET_POST, 1u, QUIET_CHANNEL, next - 60));
    quiet_make(test, next, QUIET_LATER);
    quiet_tick(test, (uint32_t)(next - 60 - SCHED_BENCH_START_UTC));
    CHECK_EQ_U64(test, quiet_result.due_count, 1);
    quiet_tick(test, 60u);
    CHECK_EQ_U64(test, quiet_result.due_count, 0);
    CHECK(test, quiet_result.is_held);
}

static void t_nobody_knows_of_an_unknown_plan(ctest_t *test) {
    schedule_entry other = {.channel = QUIET_CHANNEL};
    quiet_open(test);
    quiet_make(test, SCHED_BENCH_START_UTC + 100, QUIET_LATER);
    CHECK(test, !schedule_day_turned_quiet(sched_bench_state(), sched_bench_rules(), &other, SCHED_BENCH_START_UTC + 100));
    CHECK(test, !schedule_day_turned_quiet(sched_bench_state(), sched_bench_rules(), NULL, SCHED_BENCH_START_UTC + 100));
    CHECK(test, !schedule_day_turned_quiet(sched_bench_state(), NULL, &sched_bench_state()->entries[0], SCHED_BENCH_START_UTC + 100));
    CHECK(test, schedule_day_turned_quiet(sched_bench_state(), sched_bench_rules(), &sched_bench_state()->entries[0], SCHED_BENCH_START_UTC + 100));
}

CTEST_SUITE("schedule_quiet",
            {"a_day_made_quiet_later_holds_until_the_limit", t_a_day_made_quiet_later_holds_until_the_limit},
            {"a_day_quiet_before_the_plan_does_not_hold", t_a_day_quiet_before_the_plan_does_not_hold},
            {"the_day_of_the_sending_counts_too", t_the_day_of_the_sending_counts_too},
            {"nobody_knows_of_an_unknown_plan", t_nobody_knows_of_an_unknown_plan})
