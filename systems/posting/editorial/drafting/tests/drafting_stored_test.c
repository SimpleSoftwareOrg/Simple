#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static drafting_state local_state;

static void t_corrupt_stored_records_increment_unapplied(ctest_t *test) {
    editorial_planning_window_set bad_window = {.days_before = 999};
    editorial_route_set bad_route = {.route_id = 65, .channel = 1, .enabled = 1, .lang = "en"};
    calendar_event_set bad_event = {.start_utc = 200, .end_utc = 100, .brand = 1, .status = 1};
    editorial_pub_attention bad_attention = {.revision = 1, .channel = 1, .reason = 6};
    ev_head head;
    drafting_init(&local_state);
    memset(&head, 0, sizeof head);
    head.kind = EDITORIAL_PLANNING_WINDOW_SET;
    head.len = sizeof bad_window;
    CHECK(test, drafting_fold(&local_state, &head, &bad_window));
    CHECK_EQ_U64(test, drafting_window_days(&local_state), 30);
    head.kind = EDITORIAL_ROUTE_SET;
    head.len = sizeof bad_route;
    CHECK(test, drafting_fold(&local_state, &head, &bad_route));
    head.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET;
    head.len = sizeof bad_event;
    CHECK(test, drafting_fold(&local_state, &head, &bad_event));
    head.kind = EDITORIAL_PUB_ATTENTION_NEEDED;
    head.len = sizeof bad_attention;
    CHECK(test, drafting_fold(&local_state, &head, &bad_attention));
    CHECK_EQ_U64(test, drafting_unapplied_count(&local_state), 4);
}

static void t_event_capacity_stops_at_128(ctest_t *test) {
    ev_head head;
    calendar_event_set event;
    drafting_init(&local_state);
    memset(&head, 0, sizeof head);
    head.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET;
    head.len = sizeof event;
    for (uint32_t num = 1; num <= DRAFTING_EVENTS_CAP + 1; num++) {
        memset(&event, 0, sizeof event);
        drafting_bench_event_id(event.event_id, num);
        event.start_utc = 100;
        event.end_utc = 200;
        event.brand = 1;
        event.status = 1;
        CHECK(test, drafting_fold(&local_state, &head, &event));
    }
    CHECK_EQ_U64(test, local_state.event_count, DRAFTING_EVENTS_CAP);
    CHECK_EQ_U64(test, drafting_unapplied_count(&local_state), 1);
}

static void t_extreme_timestamps_do_not_overflow_window_checks(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    calendar_event_set event;
    CHECK(test, drafting_bench_open());
    drafting_bench_set_time(-1000000);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    memset(&event, 0, sizeof event);
    drafting_bench_event_id(event.event_id, 1);
    event.start_utc = INT64_MAX;
    event.end_utc = INT64_MAX;
    event.brand = 1;
    event.status = 1;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_waiting_count(drafting_bench_state()), 1);
}

CTEST_SUITE("drafting_stored",
            {"corrupt_stored_records_increment_unapplied",
             t_corrupt_stored_records_increment_unapplied},
            {"event_capacity_stops_at_128", t_event_capacity_stops_at_128},
            {"extreme_timestamps_do_not_overflow_window_checks",
             t_extreme_timestamps_do_not_overflow_window_checks})
