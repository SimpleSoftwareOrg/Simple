#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static drafting_state drafting_audit_caps_state;

static calendar_event_set drafting_audit_caps_event(uint32_t number, int64_t days_ahead) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + days_ahead * 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + days_ahead * 86400 + 10000,
                                .brand = 1, .status = 1, .kind = 0};
    drafting_audit_fill_id(event.event_id, number);
    return event;
}

static void drafting_audit_caps_seed_waiting(ctest_t *test, uint32_t count) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    for (uint32_t number = 1; number <= count; number++) {
        calendar_event_set event = drafting_audit_caps_event(number, 35);
        CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    }
    drafting_bench_forget();
    drafting_bench_advance(6 * 86400);
}

static editorial_post_drafted drafting_audit_caps_post_fact(uint32_t number, uint32_t event_number) {
    editorial_post_drafted event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.post_id, number);
    drafting_audit_fill_id(event.event_id, event_number);
    event.revision = 1;
    event.channel = 1;
    event.brand = 1;
    event.kind = 0;
    event.lang[0] = 'e';
    event.lang[1] = 'n';
    event.origin = 1;
    return event;
}

static void drafting_audit_caps_seed_posts(ctest_t *test, uint32_t count) {
    drafting_audit_bench_open(test);
    for (uint32_t number = 1; number <= count; number++) {
        editorial_post_drafted event = drafting_audit_caps_post_fact(number, 1);
        CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_DRAFTED, &event, sizeof event, true), EVTEST_OK);
    }
    drafting_bench_forget();
}

static void drafting_audit_caps_stale_case(ctest_t *test, uint32_t count) {
    drafting_audit_caps_seed_posts(test, count);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 0, "one"), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 64);
}

static void drafting_audit_caps_withdraw_case(ctest_t *test, uint32_t count) {
    uint8_t event_id[16];
    drafting_audit_fill_id(event_id, 1);
    drafting_audit_caps_seed_posts(test, count);
    CHECK_EQ_I64(test, drafting_bench_remove_event(event_id), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 64);
}

static void drafting_audit_caps_seed_live(ctest_t *test, const uint8_t post_id[16], uint32_t number) {
    editorial_pub_due due;
    editorial_pub_live live;
    memset(&due, 0, sizeof due);
    drafting_audit_fill_id(due.pub_id, number);
    memcpy(due.post_id, post_id, 16);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true), EVTEST_OK);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    live.actor = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true), EVTEST_OK);
}

static void drafting_audit_caps_attention_case(ctest_t *test, uint32_t count) {
    editorial_post_drafted post = drafting_audit_caps_post_fact(1, 1);
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 4, .kind = 0};
    drafting_audit_fill_id(event.event_id, 1);
    drafting_audit_bench_open(test);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_DRAFTED, &post, sizeof post, true), EVTEST_OK);
    for (uint32_t number = 1; number <= count; number++) {
        drafting_audit_caps_seed_live(test, post.post_id, number);
    }
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 64);
}

static void t_constants_and_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, DRAFTING_EVENTS_CAP, 128);
    CHECK_EQ_U64(test, DRAFTING_POSTS_CAP, 2048);
    CHECK_EQ_U64(test, DRAFTING_PUBS_CAP, 4096);
    CHECK_EQ_U64(test, DRAFTING_ROUTES_CAP, 64);
    CHECK_EQ_U64(test, DRAFTING_CHANNELS_CAP, 16);
    CHECK_EQ_U64(test, DRAFTING_TICK_BATCH_MAX, 16);
    CHECK_EQ_U64(test, DRAFTING_ACTION_BATCH_MAX, 64);
    CHECK_EQ_U64(test, DRAFTING_WINDOW_MIN_DAYS, 1);
    CHECK_EQ_U64(test, DRAFTING_WINDOW_DEFAULT_DAYS, 30);
    CHECK_EQ_U64(test, DRAFTING_WINDOW_MAX_DAYS, 365);
    CHECK_EQ_U64(test, DRAFTING_SECONDS_PER_DAY, 86400);
    CHECK_EQ_U64(test, DRAFTING_EVENT_BYTES, 23880);
    CHECK_EQ_U64(test, DRAFTING_ROUTE_BYTES, 16);
    CHECK_EQ_U64(test, DRAFTING_CHANNEL_BYTES, 40);
    CHECK_EQ_U64(test, DRAFTING_POST_BYTES, 88);
    CHECK_EQ_U64(test, DRAFTING_PUB_BYTES, 40);
    CHECK_EQ_U64(test, DRAFTING_STATE_BYTES, 3472088);
    CHECK_EQ_U64(test, sizeof(drafting_state), 3472088);
    CHECK_EQ_U64(test, sizeof(drafting_scratch), 36848);
}

static void t_tick_batch_sixteen_at_value_wakes_in_an_hour(ctest_t *test) {
    clock_wake wake = {0};
    const unsigned char *raw;
    uint32_t length = 0;
    drafting_audit_bench_open(test);
    drafting_audit_caps_seed_waiting(test, 16);
    CHECK_EQ_I64(test, drafting_bench_tick(6 * 86400), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 16);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
    raw = drafting_bench_record(EDITORIAL_CLOCK_WAKE, 0, &length);
    if (raw != NULL && length == sizeof wake) memcpy(&wake, raw, sizeof wake);
    CHECK_EQ_U64(test, wake.after_s, 3600);
}

static void t_tick_batch_seventeen_caps_at_16_and_wakes(ctest_t *test) {
    clock_wake wake;
    const unsigned char *raw;
    uint32_t length = 0;
    drafting_audit_bench_open(test);
    drafting_audit_caps_seed_waiting(test, 17);
    CHECK_EQ_I64(test, drafting_bench_tick(6 * 86400), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 16);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
    raw = drafting_bench_record(EDITORIAL_CLOCK_WAKE, 0, &length);
    CHECK(test, raw != NULL && length == sizeof wake);
    if (raw != NULL) {
        memcpy(&wake, raw, sizeof wake);
        CHECK_EQ_U64(test, wake.after_s, 1);
    }
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(6 * 86400 + 1), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
}

static void t_stale_batch_cap_64_at_value(ctest_t *test) {
    drafting_audit_caps_stale_case(test, 64);
}

static void t_stale_batch_cap_64_one_past(ctest_t *test) {
    drafting_audit_caps_stale_case(test, 65);
}

static void t_withdraw_batch_cap_64_at_value(ctest_t *test) {
    drafting_audit_caps_withdraw_case(test, 64);
}

static void t_withdraw_batch_cap_64_one_past(ctest_t *test) {
    drafting_audit_caps_withdraw_case(test, 65);
}

static void t_attention_batch_cap_64_at_value(ctest_t *test) {
    drafting_audit_caps_attention_case(test, 64);
}

static void t_attention_batch_cap_64_one_past(ctest_t *test) {
    drafting_audit_caps_attention_case(test, 65);
}

static void t_window_boundary_30_days_at_value_and_one_past(ctest_t *test) {
    calendar_event_set edge = drafting_audit_caps_event(1, 30);
    calendar_event_set beyond = drafting_audit_caps_event(2, 30);
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    drafting_audit_bench_open(test);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    drafting_bench_set_time(DRAFTING_BENCH_START_UTC);
    CHECK_EQ_I64(test, drafting_bench_put_event(&edge), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    drafting_bench_forget();
    beyond.start_utc += 1;
    beyond.end_utc += 1;
    CHECK_EQ_I64(test, drafting_bench_put_event(&beyond), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_waiting_count(drafting_bench_state()), 1);
}

static void t_unapplied_saturates_at_uint32_max(ctest_t *test) {
    editorial_planning_window_set event = {.days_before = 0};
    drafting_init(&drafting_audit_caps_state);
    drafting_audit_caps_state.unapplied = UINT32_MAX;
    CHECK(test, drafting_audit_fold_raw(&drafting_audit_caps_state, EDITORIAL_PLANNING_WINDOW_SET,
                                        sizeof event, &event));
    CHECK_EQ_U64(test, drafting_unapplied_count(&drafting_audit_caps_state), UINT32_MAX);
}

CTEST_SUITE("drafting_audit_caps",
            {"constants_and_sizes_pinned", t_constants_and_sizes_pinned},
            {"tick_batch_sixteen_at_value_wakes_in_an_hour", t_tick_batch_sixteen_at_value_wakes_in_an_hour},
            {"tick_batch_seventeen_caps_at_16_and_wakes", t_tick_batch_seventeen_caps_at_16_and_wakes},
            {"stale_batch_cap_64_at_value", t_stale_batch_cap_64_at_value},
            {"stale_batch_cap_64_one_past", t_stale_batch_cap_64_one_past},
            {"withdraw_batch_cap_64_at_value", t_withdraw_batch_cap_64_at_value},
            {"withdraw_batch_cap_64_one_past", t_withdraw_batch_cap_64_one_past},
            {"attention_batch_cap_64_at_value", t_attention_batch_cap_64_at_value},
            {"attention_batch_cap_64_one_past", t_attention_batch_cap_64_one_past},
            {"window_boundary_30_days_at_value_and_one_past",
             t_window_boundary_30_days_at_value_and_one_past},
            {"unapplied_saturates_at_uint32_max", t_unapplied_saturates_at_uint32_max})
