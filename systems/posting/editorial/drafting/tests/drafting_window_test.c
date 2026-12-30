#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static calendar_event_set make_event(uint32_t num, int64_t days_ahead) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    drafting_bench_event_id(event.event_id, num);
    event.start_utc = DRAFTING_BENCH_START_UTC + days_ahead * 86400;
    event.end_utc = event.start_utc + 10000;
    event.brand = 1;
    event.status = 1;
    event.kind = 0;
    return event;
}

static void t_outside_window_waits_until_tick_brings_it_inside(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    calendar_event_set event = make_event(1, 40);
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_waiting_count(drafting_bench_state()), 1);
    drafting_bench_advance(10 * 86400);
    CHECK_EQ_I64(test, drafting_bench_tick(10 * 86400), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    CHECK_EQ_U64(test, drafting_waiting_count(drafting_bench_state()), 0);
}

static void seed_twenty_waiting_events(void) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    (void)drafting_bench_enable_channel(1, 1, "one");
    (void)drafting_bench_set_route(&route);
    for (uint32_t num = 1; num <= 20; num++) {
        calendar_event_set event = make_event(num, 35);
        (void)drafting_bench_put_event(&event);
    }
}

static void t_tick_caps_at_16_draft_requests_and_finishes_on_next_tick(ctest_t *test) {
    clock_wake wake;
    const unsigned char *raw;
    uint32_t len = 0;
    CHECK(test, drafting_bench_open());
    seed_twenty_waiting_events();
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_waiting_count(drafting_bench_state()), 20);
    drafting_bench_forget();
    drafting_bench_advance(6 * 86400);
    CHECK_EQ_I64(test, drafting_bench_tick(6 * 86400), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 16);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
    raw = drafting_bench_record(EDITORIAL_CLOCK_WAKE, 0, &len);
    CHECK(test, raw != NULL && len == 8);
    memcpy(&wake, raw, sizeof wake);
    CHECK_EQ_U64(test, wake.after_s, 1);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(6 * 86400 + 1), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 4);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(6 * 86400 + 2), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
}

static void t_duplicate_fact_and_restart_create_no_second_draft(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    calendar_event_set event = make_event(1, 5);
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK(test, drafting_bench_restart());
    CHECK_EQ_I64(test, drafting_bench_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
}

static void t_planning_window_bounds_and_widening(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    calendar_event_set event = make_event(1, 50);
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_set_window(0), EVTEST_INVALID);
    CHECK_EQ_I64(test, drafting_bench_set_window(366), EVTEST_INVALID);
    CHECK_EQ_I64(test, drafting_bench_set_window(60), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_window_days(drafting_bench_state()), 60);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_tick(DRAFTING_BENCH_START_UTC), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    CHECK_EQ_I64(test, drafting_bench_set_window(1), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_window(365), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_window_days(drafting_bench_state()), 365);
}

static uint32_t last_wake_after(void) {
    clock_wake wake = {0};
    uint32_t len = 0;
    uint32_t count = drafting_bench_count(EDITORIAL_CLOCK_WAKE);
    const unsigned char *raw = count > 0u ? drafting_bench_record(EDITORIAL_CLOCK_WAKE, count - 1u, &len) : NULL;
    if (raw != NULL && len == sizeof wake) memcpy(&wake, raw, sizeof wake);
    return wake.after_s;
}

static void t_waiting_event_asks_for_a_tick_after_quiet(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    calendar_event_set event = make_event(1, 60);
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, last_wake_after(), 3600);
    drafting_bench_advance(86400);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, last_wake_after(), 1);
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(86402), EVTEST_OK);
    CHECK_EQ_U64(test, last_wake_after(), 3600);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_set_window(50), EVTEST_OK);
    CHECK_EQ_U64(test, last_wake_after(), 1);
}

static void t_every_tick_clears_the_pending_wake(ctest_t *test) {
    CHECK(test, drafting_bench_open());
    seed_twenty_waiting_events();
    CHECK_EQ_I64(test, drafting_bench_tick(1), EVTEST_OK);
    for (uint32_t round = 1; round <= 3u; round++) {
        drafting_bench_forget();
        CHECK_EQ_I64(test, drafting_bench_set_window(1), EVTEST_OK);
        CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
        CHECK_EQ_U64(test, drafting_bench_state()->wake_s, 1);
        drafting_bench_advance(1);
        CHECK_EQ_I64(test, drafting_bench_tick(round + 1u), EVTEST_OK);
        CHECK_EQ_U64(test, last_wake_after(), 3600);
        CHECK_EQ_U64(test, drafting_bench_state()->wake_s, 3600);
    }
}

static void late_event_waits_for_one_tick(ctest_t *test, int64_t days_ahead, uint32_t drafts) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    calendar_event_set event = make_event(1, days_ahead);
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_tick(1), EVTEST_OK);
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(2), EVTEST_OK);
    drafting_bench_forget();
    drafting_bench_set_time(DRAFTING_BENCH_START_UTC - 86400);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_total(), 1);
    CHECK_EQ_U64(test, last_wake_after(), 1);
    drafting_bench_forget();
    drafting_bench_set_time(DRAFTING_BENCH_START_UTC + 2);
    CHECK_EQ_I64(test, drafting_bench_tick(3), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), drafts);
}

static void t_late_event_inside_the_window_waits_for_the_tick(ctest_t *test) {
    late_event_waits_for_one_tick(test, 5, 1);
}

static void t_late_event_before_its_window_waits_for_both(ctest_t *test) {
    late_event_waits_for_one_tick(test, 40, 0);
    CHECK_EQ_U64(test, last_wake_after(), 3600);
    drafting_bench_advance(10 * 86400);
    CHECK_EQ_I64(test, drafting_bench_tick(10 * 86400), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
}

CTEST_SUITE("drafting_window",
            {"late_event_inside_the_window_waits_for_the_tick", t_late_event_inside_the_window_waits_for_the_tick},
            {"late_event_before_its_window_waits_for_both", t_late_event_before_its_window_waits_for_both},
            {"waiting_event_asks_for_a_tick_after_quiet", t_waiting_event_asks_for_a_tick_after_quiet},
            {"every_tick_clears_the_pending_wake", t_every_tick_clears_the_pending_wake},
            {"outside_window_waits_until_tick_brings_it_inside",
             t_outside_window_waits_until_tick_brings_it_inside},
            {"tick_caps_at_16_draft_requests_and_finishes_on_next_tick",
             t_tick_caps_at_16_draft_requests_and_finishes_on_next_tick},
            {"duplicate_fact_and_restart_create_no_second_draft",
             t_duplicate_fact_and_restart_create_no_second_draft},
            {"planning_window_bounds_and_widening", t_planning_window_bounds_and_widening})
