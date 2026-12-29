#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static calendar_event_set make_event(uint32_t num, int64_t start_offset, uint8_t brand, uint8_t kind) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    drafting_bench_event_id(event.event_id, num);
    event.start_utc = DRAFTING_BENCH_START_UTC + start_offset;
    event.end_utc = event.start_utc + 14400;
    event.brand = brand;
    event.status = 1;
    event.kind = kind;
    return event;
}

static void t_limits_and_default_window_pinned_by_value(ctest_t *test) {
    CHECK(test, drafting_bench_open());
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
    CHECK_EQ_U64(test, drafting_window_days(drafting_bench_state()), 30);
}

static void seed_routing_fixture(void) {
    drafting_bench_route route_one = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                      .enabled = 1, .lang = "en"};
    drafting_bench_route route_two = {.route_id = 2, .channel = 3, .brand = 0, .kind_mask = 3,
                                      .enabled = 1, .lang = "bg"};
    drafting_bench_route route_other = {.route_id = 3, .channel = 4, .brand = 2, .kind_mask = 1,
                                        .enabled = 1, .lang = "en"};
    drafting_bench_route route_off = {.route_id = 4, .channel = 5, .brand = 1, .kind_mask = 1,
                                      .enabled = 0, .lang = "en"};
    drafting_bench_route route_chan_off = {.route_id = 5, .channel = 6, .brand = 1, .kind_mask = 1,
                                           .enabled = 1, .lang = "en"};
    (void)drafting_bench_enable_channel(1, 1, "one");
    (void)drafting_bench_enable_channel(3, 1, "three");
    (void)drafting_bench_enable_channel(4, 1, "four");
    (void)drafting_bench_enable_channel(5, 1, "five");
    (void)drafting_bench_enable_channel(6, 0, "six");
    (void)drafting_bench_set_route(&route_one);
    (void)drafting_bench_set_route(&route_two);
    (void)drafting_bench_set_route(&route_other);
    (void)drafting_bench_set_route(&route_off);
    (void)drafting_bench_set_route(&route_chan_off);
}

static void t_published_event_drafts_only_routed_enabled_channels(ctest_t *test) {
    static drafting_bench_draft_view first;
    static drafting_bench_draft_view second;
    calendar_event_set event = make_event(1, 86400, 1, 0);
    uint8_t channels[8] = {0};
    CHECK(test, drafting_bench_open());
    seed_routing_fixture();
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 2);
    CHECK(test, drafting_bench_read_draft(EDITORIAL_DRAFT_WANTED, 0, &first));
    CHECK(test, drafting_bench_read_draft(EDITORIAL_DRAFT_WANTED, 1, &second));
    CHECK_EQ_U64(test, first.req.channel, 1);
    CHECK_EQ_U64(test, second.req.channel, 3);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    CHECK_EQ_U64(test, drafting_event_channels(drafting_bench_state(), event.event_id, channels, 8), 2);
    CHECK_EQ_U64(test, channels[0], 1);
    CHECK_EQ_U64(test, channels[1], 3);
}

static void t_extra_brands_and_require_named_flags_enforced(ctest_t *test) {
    drafting_bench_route route_extra = {.route_id = 1, .channel = 2, .brand = 3, .kind_mask = 2,
                                        .enabled = 1, .flags = 3, .lang = "en"};
    calendar_event_set event = make_event(2, 86400, 1, 1);
    event.extra_brands = 4u;
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(2, 1, "two"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route_extra), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_put_name(event.event_id, "Named Night"), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
}

static void t_disabling_route_or_channel_stales_unapproved_draft(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    calendar_event_set event = make_event(3, 86400, 1, 0);
    editorial_stale_wanted stale;
    const unsigned char *raw;
    uint32_t len = 0;
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    route.enabled = 0;
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1);
    raw = drafting_bench_record(EDITORIAL_STALE_WANTED, 0, &len);
    CHECK(test, raw != NULL && len == 32);
    memcpy(&stale, raw, sizeof stale);
    CHECK_EQ_U64(test, stale.reason, 5);
    drafting_bench_forget();
    route.enabled = 1;
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 0, "one"), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1);
}

static void t_selectors_expose_routing_table_and_channels(ctest_t *test) {
    drafting_bench_route route_a = {.route_id = 2, .channel = 1, .brand = 1, .kind_mask = 1,
                                    .enabled = 1, .lang = "en"};
    drafting_bench_route route_b = {.route_id = 10, .channel = 4, .brand = 0, .kind_mask = 15,
                                    .enabled = 1, .lang = "bg"};
    drafting_route routes[4];
    drafting_channel channels[4];
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(4, 1, "four"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route_b), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route_a), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_routes(drafting_bench_state(), routes, 4), 2);
    CHECK_EQ_U64(test, routes[0].route_id, 2);
    CHECK_EQ_U64(test, routes[1].route_id, 10);
    CHECK_EQ_U64(test, drafting_channels(drafting_bench_state(), channels, 4), 2);
    CHECK_EQ_U64(test, channels[0].channel, 1);
    CHECK_EQ_U64(test, channels[1].channel, 4);
}

CTEST_SUITE("drafting_route",
            {"limits_and_default_window_pinned_by_value", t_limits_and_default_window_pinned_by_value},
            {"published_event_drafts_only_routed_enabled_channels",
             t_published_event_drafts_only_routed_enabled_channels},
            {"extra_brands_and_require_named_flags_enforced",
             t_extra_brands_and_require_named_flags_enforced},
            {"disabling_route_or_channel_stales_unapproved_draft",
             t_disabling_route_or_channel_stales_unapproved_draft},
            {"selectors_expose_routing_table_and_channels",
             t_selectors_expose_routing_table_and_channels})
