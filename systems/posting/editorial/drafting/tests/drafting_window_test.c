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
    drafting_bench_enable_channel(1, 1, "one");
    drafting_bench_set_route(&route);
    for (uint32_t num = 1; num <= 20; num++) {
        calendar_event_set event = make_event(num, 35);
        drafting_bench_put_event(&event);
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
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    CHECK_EQ_I64(test, drafting_bench_set_window(1), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_window(365), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_window_days(drafting_bench_state()), 365);
}

CTEST_SUITE("drafting_window",
            {"outside_window_waits_until_tick_brings_it_inside",
             t_outside_window_waits_until_tick_brings_it_inside},
            {"tick_caps_at_16_draft_requests_and_finishes_on_next_tick",
             t_tick_caps_at_16_draft_requests_and_finishes_on_next_tick},
            {"duplicate_fact_and_restart_create_no_second_draft",
             t_duplicate_fact_and_restart_create_no_second_draft},
            {"planning_window_bounds_and_widening", t_planning_window_bounds_and_widening})
