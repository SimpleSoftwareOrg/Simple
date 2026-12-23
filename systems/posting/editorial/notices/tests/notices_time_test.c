#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notices/tests/notices_bench.h"

enum { TIME_SPRING = 1806195600, TIME_AUTUMN = 1824944400 };

static notices_bench time_bench;

static editorial_notices_set times(uint16_t daily, uint16_t from, uint16_t until) {
    return (editorial_notices_set){.daily_min = daily, .quiet_from_min = from, .quiet_to_min = until};
}

static void t_notices_quiet_hours_may_cross_midnight(ctest_t *test) {
    const editorial_notices_set night = times(600u, 1380u, 540u);
    CHECK(test, notices_is_quiet(&night, 1380u) && notices_is_quiet(&night, 0u) && notices_is_quiet(&night, 539u));
    CHECK(test, !notices_is_quiet(&night, 540u) && !notices_is_quiet(&night, 1379u));
}

static void t_notices_quiet_hours_may_be_at_noon_or_none(ctest_t *test) {
    const editorial_notices_set noon = times(600u, 720u, 840u);
    const editorial_notices_set none = times(600u, 540u, 540u);
    CHECK(test, notices_is_quiet(&noon, 720u) && !notices_is_quiet(&noon, 840u) && !notices_is_quiet(&noon, 719u));
    for (uint32_t minute = 0; minute < EDITORIAL_NOTICES_DAY_MINUTES; minute++) CHECK(test, !notices_is_quiet(&none, minute));
}

static void t_notices_daily_time_must_not_be_quiet(ctest_t *test) {
    const editorial_notices_set good = times(540u, 1380u, 540u);
    const editorial_notices_set quiet = times(539u, 1380u, 540u);
    const editorial_notices_set late = times(1440u, 1380u, 540u);
    CHECK(test, notices_times_valid(&good));
    CHECK(test, !notices_times_valid(&quiet));
    CHECK(test, !notices_times_valid(&late));
}

static void t_notices_quiet_hours_hold_back_everything(ctest_t *test) {
    int64_t evening = NOTICES_BENCH_NOON + 11 * 3600;
    notices_bench_open(&time_bench);
    (void)notices_bench_alert(&time_bench, POSTING_ALERT_CHANNEL_HALTED, evening);
    notices_bench_switch(&time_bench, 1u, evening);
    CHECK_EQ_U64(test, notices_bench_run(&time_bench, evening + 120, NOTICES_BENCH_NOON + 21 * 3600), 0u);
    CHECK(test, notices_bench_tick(&time_bench, NOTICES_BENCH_NOON + 21 * 3600));
}

static void time_zone(void) {
    rules_zone_set *zone = &posting_view_bench_rules()->zone;
    zone->std_offset_s = 7200;
    zone->dst_offset_s = 10800;
    zone->dst_start = (rules_dst_switch){.month = 3u, .hour_utc = 1u};
    zone->dst_end = (rules_dst_switch){.month = 10u, .hour_utc = 1u};
}

static bool worth_a_look(int64_t utc) {
    int64_t hour = utc % NOTICES_BENCH_DAY / 3600;
    return hour % 6 == 0 || (hour >= 6 && hour <= 9);
}

static void daily_over(ctest_t *test, int64_t change) {
    int64_t from = change - change % NOTICES_BENCH_DAY - 2 * NOTICES_BENCH_DAY;
    uint32_t daily = 0u;
    notices_bench_open(&time_bench);
    time_zone();
    notices_bench_switch(&time_bench, 1u, from);
    for (int64_t utc = from; utc < from + 5 * NOTICES_BENCH_DAY; utc += 3600) {
        if (!worth_a_look(utc)) continue;
        const notices_facts facts = notices_bench_facts(utc);
        if (utc % NOTICES_BENCH_DAY == 0) {
            (void)notices_bench_alert(&time_bench, POSTING_ALERT_WEEK_BATCH_INCOMPLETE, utc);
        }
        if (!notices_bench_tick(&time_bench, utc)) continue;
        CHECK_EQ_U64(test, notices_now(&facts).is_quiet, 0u);
        CHECK(test, daily == 0u || notices_now(&facts).minute == NOTICES_DAILY_DEFAULT_MIN);
        daily += 1u;
    }
    CHECK_EQ_U64(test, daily, 5u);
}

static void t_notices_one_daily_message_over_a_clock_change(ctest_t *test) {
    daily_over(test, TIME_SPRING);
    daily_over(test, TIME_AUTUMN);
}

static void t_notices_two_daily_messages_are_half_a_day_apart(ctest_t *test) {
    int64_t first = NOTICES_BENCH_NOON + 2 * 3600;
    notices_bench_open(&time_bench);
    (void)notices_bench_alert(&time_bench, POSTING_ALERT_CHANNEL_HALTED, first);
    notices_bench_switch(&time_bench, 1u, first);
    CHECK_EQ_U64(test, notices_bench_run(&time_bench, first, first + 600), 1u);
    notices_bench_edit()->settings.daily_min = 60u;
    notices_bench_edit()->settings.quiet_from_min = 0u;
    notices_bench_edit()->settings.quiet_to_min = 0u;
    (void)notices_bench_alert(&time_bench, POSTING_ALERT_WEEK_BATCH_INCOMPLETE, first + 600);
    CHECK(test, !notices_bench_tick(&time_bench, NOTICES_BENCH_NOON + 13 * 3600));
    CHECK(test, notices_bench_tick(&time_bench, NOTICES_BENCH_NOON + 15 * 3600));
}

static void t_notices_say_nothing_while_off(ctest_t *test) {
    const notices_facts facts = notices_bench_facts(NOTICES_BENCH_NOON + 600);
    notices_bench_open(&time_bench);
    (void)notices_bench_alert(&time_bench, POSTING_ALERT_CHANNEL_HALTED, NOTICES_BENCH_NOON);
    CHECK_EQ_U64(test, notices_bench_run(&time_bench, NOTICES_BENCH_NOON, NOTICES_BENCH_NOON + 2 * NOTICES_BENCH_DAY), 0u);
    CHECK_EQ_U64(test, time_bench.wake_s, 0u);
    CHECK_EQ_U64(test, notices_plan_of(&facts).is_due, 0u);
    notices_bench_switch(&time_bench, 1u, NOTICES_BENCH_NOON);
    CHECK_EQ_U64(test, notices_plan_of(&facts).is_due, 1u);
}

static void t_notices_unknown_time_says_nothing(ctest_t *test) {
    notices_bench_open(&time_bench);
    (void)notices_bench_alert(&time_bench, POSTING_ALERT_CHANNEL_HALTED, NOTICES_BENCH_NOON);
    notices_bench_switch(&time_bench, 1u, NOTICES_BENCH_NOON);
    CHECK(test, !notices_bench_tick(&time_bench, 0));
}

static void t_notices_until_counts_to_the_next_time(ctest_t *test) {
    const notices_moment now = {.minute = 600u, .second = 30u, .is_known = 1u};
    CHECK_EQ_U64(test, notices_until(&now, 601u), 30u);
    CHECK_EQ_U64(test, notices_until(&now, 600u), 86370u);
    CHECK_EQ_U64(test, notices_until(&now, 599u), 86310u);
}

CTEST_SUITE("notices_time",
            {"quiet_hours_may_cross_midnight", t_notices_quiet_hours_may_cross_midnight},
            {"quiet_hours_may_be_at_noon_or_none", t_notices_quiet_hours_may_be_at_noon_or_none},
            {"daily_time_must_not_be_quiet", t_notices_daily_time_must_not_be_quiet},
            {"quiet_hours_hold_back_everything", t_notices_quiet_hours_hold_back_everything},
            {"one_daily_message_over_a_clock_change", t_notices_one_daily_message_over_a_clock_change},
            {"two_daily_messages_are_half_a_day_apart", t_notices_two_daily_messages_are_half_a_day_apart},
            {"say_nothing_while_off", t_notices_say_nothing_while_off},
            {"unknown_time_says_nothing", t_notices_unknown_time_says_nothing},
            {"until_counts_to_the_next_time", t_notices_until_counts_to_the_next_time})
