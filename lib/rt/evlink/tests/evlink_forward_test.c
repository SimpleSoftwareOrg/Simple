#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum {
    BODY_CAP = 24000,
    HEAD_BYTES = 16,
    ROUTE_BYTES = 16,
    START_AT = 8,
    ROUTES_AT = 2,
    FUTURE_NAME_END = 47,
    FUTURE_CATALOG_AT = 64,
    FUTURE_COUNT_AT = 68
};

static kit_host g_host;
static kit_host g_replay;
static evlink g_fresh;
static _Alignas(8) unsigned char g_windows[2 * (uint32_t)KIT_WINDOW_BYTES];
static unsigned char g_older[BODY_CAP];
static unsigned char g_newer[BODY_CAP];

static uint16_t load16(const unsigned char *bytes) {
    return (uint16_t)(bytes[0] | (bytes[1] << 8));
}

static evlink_rc begin_on(uint16_t slot, const ev_application *application) {
    evlink_rc result = evlink_kit_walk(&g_host, kit_plan(slot, application), false);
    return result == EVLINK_OK ? evlink_begin(&g_host.links) : result;
}

static uint32_t open_and_keep(ctest_t *test, uint16_t slot, const ev_application *application, unsigned char *body) {
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, kit_plan(slot, application), false), EVLINK_OK);
    CHECK_EQ_U64(test, kit_write_open(&g_host), EVLINK_OK);
    return evlink_body(&g_host.links, body, BODY_CAP);
}

static void newer_file(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_after_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_EXTRA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
}

static bool route_listed(const unsigned char *route, const unsigned char *body, uint32_t bytes, uint16_t routes) {
    uint32_t first = bytes - (uint32_t)routes * ROUTE_BYTES;
    uint16_t index;
    for (index = 0; index < routes; index++) {
        if (memcmp(body + first + (uint32_t)index * ROUTE_BYTES, route, ROUTE_BYTES) == 0) return true;
    }
    return false;
}

static void t_an_older_build_opens_a_newer_file_and_skips_its_records(ctest_t *test) {
    newer_file(test);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_future_systems(&g_host.links), 1);
    CHECK_EQ_U64(test, evlink_ahead_catalogs(&g_host.links), 2);
    CHECK(test, evlink_ahead_covers(&g_host.links, BETA, BETA_EXTRA));
    CHECK(test, evlink_is_future(&g_host.links, GAMMA));
    CHECK(test, !evlink_is_future(&g_host.links, BETA));
    CHECK(test, evlink_ahead_covers(&g_host.links, ALPHA, ALPHA_EXTRA));
    CHECK(test, !evlink_ahead_covers(&g_host.links, ALPHA, ALPHA_NOTE));
    CHECK(test, !evlink_ahead_covers(&g_host.links, GAMMA, GAMMA_NOTE));
    CHECK_EQ_U64(test, g_host.links.route_count, 4);
    CHECK(test, !g_host.links.routes[0].carried);
    CHECK(test, g_host.links.routes[1].carried && g_host.links.routes[3].carried);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
}

static void t_an_older_build_carries_the_newer_declarations_forward(ctest_t *test) {
    uint32_t older;
    uint32_t newer;
    uint16_t routes;
    uint16_t index;
    newer_file(test);
    older = open_and_keep(test, 1, &evlink_pair_application, g_older);
    newer = open_and_keep(test, 0, &evlink_after_application, g_newer);
    CHECK(test, older > 0);
    CHECK_EQ_U64(test, older, newer);
    CHECK_EQ_I64(test, memcmp(g_older, g_newer, START_AT), 0);
    routes = load16(g_older + ROUTES_AT);
    CHECK_EQ_U64(test, routes, 4);
    CHECK_EQ_I64(test, memcmp(g_older + HEAD_BYTES, g_newer + HEAD_BYTES, older - HEAD_BYTES - routes * ROUTE_BYTES), 0);
    for (index = 0; index < routes; index++) {
        const unsigned char *route = g_older + older - (uint32_t)(routes - index) * ROUTE_BYTES;
        CHECK(test, route_listed(route, g_newer, newer, routes));
    }
}

static void t_the_newer_build_returns_and_delivers_the_backlog_into_its_system(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_after_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 4), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_after_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, GAMMA), 4);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, link_kit_replay(&g_replay, kit_plan(1, &evlink_after_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_replay.links, GAMMA), 0);
    CHECK_EQ_U64(test, evlink_pending(&g_replay.links, BETA), 0);
}

static void t_a_known_kind_routed_into_a_known_system_is_unsafe(ctest_t *test) {
    uint64_t size;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &after_unsafe_application)), EVLINK_OK);
    size = link_kit_file_size();
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_UNSAFE);
    CHECK_EQ_U64(test, evlink_begin(&g_host.links), EVLINK_UNSAFE);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 1);
    CHECK_EQ_U64(test, link_kit_file_size(), size);
}

static void t_carrying_past_the_route_slots_is_routes_full(ctest_t *test) {
    uint64_t size;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, evlink_wide_application())), EVLINK_OK);
    size = link_kit_file_size();
    CHECK_EQ_U64(test, begin_on(1, wide_fewer_application(false)), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, EV_MAX_ROUTES);
    CHECK_EQ_U64(test, begin_on(1, wide_fewer_application(true)), EVLINK_ROUTES_FULL);
    CHECK_EQ_U64(test, link_kit_file_size(), size);
}

static void t_an_undeclared_removal_is_unsafe(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_UNSAFE);
}

static void t_a_declared_removal_with_nothing_pending_opens(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &pair_retiring_application), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, 1);
}

static void t_a_declared_removal_with_records_pending_is_dropped(ctest_t *test) {
    uint16_t route = 0;
    uint64_t offset = 0;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &pair_retiring_application), EVLINK_DROPPED);
    CHECK(test, evlink_dropped_at(&g_host.links, &route, &offset));
    CHECK_EQ_U64(test, route, 1);
}

static void t_a_declared_removal_then_a_rollback_to_the_older_build_opens(ctest_t *test) {
    uint64_t end;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_retiring_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    end = link_kit_file_size();
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    CHECK(test, !g_host.links.routes[1].known);
    CHECK_EQ_U64(test, g_host.links.routes[1].since, end);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
}

static void t_a_head_mismatch_within_the_build_still_refuses(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, kit_plan(1, &evlink_pair_forked_application), false), EVLINK_CATALOG);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, kit_plan(1, &evlink_pair_forked_application), false), EVLINK_CATALOG);
}

static void t_a_renamed_system_still_refuses(ctest_t *test) {
    newer_file(test);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, kit_plan(1, &evlink_pair_renamed_application), false), EVLINK_SYSTEMS);
}

static void t_replay_stays_strict_on_a_newer_file(ctest_t *test) {
    newer_file(test);
    CHECK_EQ_U64(test, link_kit_replay(&g_replay, kit_plan(1, &evlink_pair_application)), EVLINK_SYSTEMS);
    CHECK_EQ_U64(test, link_kit_replay(&g_replay, kit_plan(1, &trio_application)), EVLINK_CATALOG);
    CHECK(test, !evlink_is_future(&g_replay.links, GAMMA));
}

static evlink_rc apply_body(const unsigned char *body, uint32_t bytes) {
    evlink_args args = {kit_plan(1, &evlink_pair_application), &g_host.file, g_windows, KIT_WINDOW_BYTES, false, NULL, 0};
    rawfile_record record;
    if (!evlink_init(&g_fresh, &args)) return EVLINK_ARG;
    memset(&record, 0, sizeof record);
    record.type = RAWFILE_OPEN;
    record.size = (uint32_t)(16u + ((bytes + 7u) & ~7u));
    record.offset = 1048576;
    record.group = 1048576;
    record.body = body;
    record.body_bytes = bytes;
    return evlink_apply(&g_fresh, &record);
}

static void t_a_future_system_keeps_its_framing_checks(ctest_t *test) {
    uint32_t bytes;
    uint32_t future;
    newer_file(test);
    bytes = open_and_keep(test, 0, &evlink_after_application, g_newer);
    g_newer[START_AT] = 1;
    future = bytes - 4u * ROUTE_BYTES - (64u + 40u * 3u);
    CHECK_EQ_U64(test, apply_body(g_newer, bytes), EVLINK_OK);
    memcpy(g_older, g_newer, bytes);
    g_older[future + FUTURE_NAME_END] = 'x';
    CHECK_EQ_U64(test, apply_body(g_older, bytes), EVLINK_CORRUPT);
    memcpy(g_older, g_newer, bytes);
    g_older[future + FUTURE_CATALOG_AT + 40] = 0;
    CHECK_EQ_U64(test, apply_body(g_older, bytes), EVLINK_CORRUPT);
    memcpy(g_older, g_newer, bytes);
    g_older[future + FUTURE_COUNT_AT] = 0;
    g_older[future + FUTURE_COUNT_AT + 1] = 16;
    CHECK_EQ_U64(test, apply_body(g_older, bytes), EVLINK_CATALOG);
    memcpy(g_older, g_newer, bytes);
    g_older[future + 8] = 1;
    CHECK_EQ_U64(test, apply_body(g_older, bytes), EVLINK_OK);
}

static void t_the_same_build_writes_the_same_open_bytes(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    CHECK(test, link_kit_start());
    first = open_and_keep(test, 0, &evlink_pair_application, g_older);
    second = open_and_keep(test, 1, &evlink_pair_application, g_newer);
    CHECK_EQ_U64(test, first, 376);
    CHECK_EQ_U64(test, second, first);
    CHECK_EQ_U64(test, g_newer[START_AT], 2);
    g_newer[START_AT] = 1;
    CHECK_EQ_I64(test, memcmp(g_older, g_newer, first), 0);
    CHECK_EQ_U64(test, evlink_future_systems(&g_host.links), 0);
    CHECK_EQ_U64(test, evlink_ahead_catalogs(&g_host.links), 0);
}

CTEST_SUITE("evlink_forward",
            {"an_older_build_opens_a_newer_file_and_skips_its_records",
             t_an_older_build_opens_a_newer_file_and_skips_its_records},
            {"an_older_build_carries_the_newer_declarations_forward",
             t_an_older_build_carries_the_newer_declarations_forward},
            {"the_newer_build_returns_and_delivers_the_backlog_into_its_system",
             t_the_newer_build_returns_and_delivers_the_backlog_into_its_system},
            {"a_known_kind_routed_into_a_known_system_is_unsafe", t_a_known_kind_routed_into_a_known_system_is_unsafe},
            {"carrying_past_the_route_slots_is_routes_full", t_carrying_past_the_route_slots_is_routes_full},
            {"an_undeclared_removal_is_unsafe", t_an_undeclared_removal_is_unsafe},
            {"a_declared_removal_with_nothing_pending_opens", t_a_declared_removal_with_nothing_pending_opens},
            {"a_declared_removal_with_records_pending_is_dropped", t_a_declared_removal_with_records_pending_is_dropped},
            {"a_declared_removal_then_a_rollback_to_the_older_build_opens",
             t_a_declared_removal_then_a_rollback_to_the_older_build_opens},
            {"a_head_mismatch_within_the_build_still_refuses", t_a_head_mismatch_within_the_build_still_refuses},
            {"a_renamed_system_still_refuses", t_a_renamed_system_still_refuses},
            {"replay_stays_strict_on_a_newer_file", t_replay_stays_strict_on_a_newer_file},
            {"a_future_system_keeps_its_framing_checks", t_a_future_system_keeps_its_framing_checks},
            {"the_same_build_writes_the_same_open_bytes", t_the_same_build_writes_the_same_open_bytes})
