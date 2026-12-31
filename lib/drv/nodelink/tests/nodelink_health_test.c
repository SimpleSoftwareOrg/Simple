#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/nodelink/tests/kit.h"

enum { STEADY_MS = 10000, PAUSE_MS = 15000 };

static void queue_refused(uint16_t node) {
    const nodework_refused refused = {.key = {.seq = 6, .cluster = 1, .epoch = 1}, .node = node, .reason = NODEWORK_NO_ROOM};
    kit_queue_body(&(nodeframe_body){(const unsigned char *)&refused, sizeof refused, NODEFRAME_REFUSED});
}

static void t_pause(ctest_t *test) {
    for (uint32_t phase = 50; phase <= KIT_NODE_BEAT_MS; phase += 150u) {
        nodelink_kit_reset();
        kit.node_beat_at_ms = KIT_START_MS + phase;
        kit_live(3);
        CHECK(test, nodelink_kit_start());
        CHECK(test, kit_run_until(STEADY_MS));
        CHECK_EQ_U64(test, link_seen()->changes, 3u);
        link_pass(PAUSE_MS);
        CHECK(test, kit.queue_count >= 21u);
        CHECK(test, kit_run_until(kit_now() + STEADY_MS));
        CHECK_EQ_U64(test, kit_changes(NODEWORK_HEALTHY), 3u);
        CHECK_EQ_U64(test, link_seen()->changes, 3u);
    }
}

static void t_silence(ctest_t *test) {
    nodelink_kit_reset();
    kit_live(3);
    CHECK(test, nodelink_kit_start());
    CHECK(test, kit_run_until(STEADY_MS));
    kit_live(2);
    CHECK(test, kit_run_until(STEADY_MS + 8000));
    CHECK_EQ_U64(test, link_seen()->changes, 4u);
    CHECK_EQ_U64(test, link_seen()->changed[3].node, 2u);
    CHECK_EQ_U64(test, link_seen()->changed[3].health, NODEWORK_SUSPECT);
}

static void t_idle(ctest_t *test) {
    drv port;
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    port = nodelink_driver(&kit.link);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 0u);
    CHECK(test, nodelink_kit_turn());
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), NODELINK_BEAT_MS);
    link_pass(700);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 1300u);
    link_pass(1300);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 0u);
    CHECK(test, nodelink_kit_turn());
    kit.turns = 0;
    kit.waits = 0;
    kit.nodes[0].beats = 0;
    CHECK(test, kit_run_until(kit_now() + 10000));
    CHECK_EQ_U64(test, kit.turns, 10000u / DRVLOOP_WAIT_MAX_MS);
    CHECK_EQ_U64(test, kit.waits, kit.turns);
    CHECK_EQ_U64(test, kit.wait_most_ms, DRVLOOP_WAIT_MAX_MS);
    CHECK_EQ_U64(test, kit.nodes[0].beats, 10000u / NODELINK_BEAT_MS);
}

static void t_beat_content(ctest_t *test) {
    nodelink_kit_reset();
    kit.watched = 1u << 0 | 1u << 2;
    kit_live(3);
    CHECK(test, nodelink_kit_start());
    CHECK(test, nodelink_kit_turn());
    CHECK_EQ_U64(test, kit.last_beat.own_ms, KIT_START_MS);
    CHECK_EQ_U64(test, kit.last_beat.heard_ms, 0u);
    CHECK(test, kit_run_until(KIT_START_MS + NODELINK_BEAT_MS));
    CHECK_EQ_U64(test, kit.nodes[0].beats, 2u);
    CHECK_EQ_U64(test, kit.nodes[1].beats, 0u);
    CHECK_EQ_U64(test, kit.nodes[2].beats, 2u);
    CHECK_EQ_U64(test, kit.last_beat.node, 2u);
    CHECK_EQ_U64(test, kit.last_beat.starts, evhost_starts(&kit.host));
    CHECK_EQ_U64(test, kit.last_beat.own_ms, KIT_START_MS + NODELINK_BEAT_MS);
    CHECK_EQ_U64(test, kit.last_beat.heard_ms, KIT_START_MS + 1500u + KIT_NODE_AHEAD_MS);
    CHECK_EQ_U64(test, kit.last_beat.heard_starts, KIT_NODE_STARTS);
}

static void t_never_stored(ctest_t *test) {
    uint64_t next;
    nodelink_kit_reset();
    kit_live(KIT_NODES);
    CHECK(test, nodelink_kit_start());
    CHECK(test, kit_run_until(STEADY_MS));
    CHECK_EQ_U64(test, link_seen()->changes, KIT_NODES);
    next = evhost_next_seq(&kit.host, KIT_SYSTEM);
    kit.nodes[0].beats = 0;
    CHECK(test, kit_run_until(STEADY_MS + 30000));
    CHECK(test, kit.nodes[0].beats >= 14u);
    CHECK_EQ_U64(test, evhost_next_seq(&kit.host, KIT_SYSTEM), next);
}

static void t_other_signs(ctest_t *test) {
    nodelink_kit_reset();
    kit.watched = 7;
    CHECK(test, nodelink_kit_start());
    for (uint32_t round = 0; round < 14u; round++) {
        kit_queue_report(0);
        queue_refused(2);
        CHECK(test, kit_run_until(kit_now() + 5000u));
    }
    CHECK_EQ_U64(test, link_seen()->reports, 14u);
    CHECK_EQ_U64(test, link_seen()->refused, 14u);
    CHECK_EQ_U64(test, link_seen()->changes, 1u);
    CHECK_EQ_U64(test, link_seen()->changed[0].node, 1u);
    CHECK_EQ_U64(test, link_seen()->changed[0].health, NODEWORK_AWAY);
}

static void t_flood(ctest_t *test) {
    const nodework_beat beat = {.node = 0};
    nodelink_kit_reset();
    kit_live(2);
    CHECK(test, nodelink_kit_start());
    CHECK(test, kit_run_until(STEADY_MS));
    kit_live(0);
    kit_queue_body(&(nodeframe_body){(const unsigned char *)&beat, sizeof beat, NODEFRAME_BEAT});
    kit.flood = true;
    for (uint32_t round = 0; round < 10u; round++) {
        link_pass(1000);
        CHECK(test, nodelink_kit_turn());
    }
    CHECK_EQ_U64(test, kit_changes(NODEWORK_SUSPECT), 2u);
}

static bool starts_with(const nodelink_config *config) {
    return nodelink_init(&kit.link, config);
}

static void t_init(ctest_t *test) {
    static const ports_clock_ops_t no_time = {NULL};
    nodelink_config good;
    nodelink_config bad;
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    good = kit.link.config;
    CHECK(test, starts_with(&good));
    CHECK(test, !starts_with(NULL));
    bad = good;
    bad.host = NULL;
    CHECK(test, !starts_with(&bad));
    bad = good;
    bad.clock.ops = NULL;
    CHECK(test, !starts_with(&bad));
    bad.clock.ops = &no_time;
    CHECK(test, !starts_with(&bad));
    nodelink_wire_ops no_wait = {good.wire.ops->send, good.wire.ops->take, NULL};
    bad = good;
    bad.wire.ops = NULL;
    CHECK(test, !starts_with(&bad));
    bad.wire.ops = &no_wait;
    CHECK(test, !starts_with(&bad));
    CHECK(test, nodelink_driver(&kit.link).inlet == NULL);
}

static void t_init_watched(ctest_t *test) {
    nodelink_config config;
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    config = kit.link.config;
    config.watched = 0;
    CHECK(test, !starts_with(&config));
    config.watched = 1u << NODEHEALTH_NODES;
    CHECK(test, !starts_with(&config));
    config.watched = 1u << NODEWORK_NODE_LAST;
    CHECK(test, starts_with(&config));
}

static void t_init_kinds(ctest_t *test) {
    nodelink_config good;
    nodelink_config bad;
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    good = kit.link.config;
    bad = good;
    bad.kinds.system = EV_MAX_SYSTEMS;
    CHECK(test, !starts_with(&bad));
    bad = good;
    bad.kinds.want = bad.kinds.report;
    CHECK(test, !starts_with(&bad));
    bad = good;
    bad.kinds.refused = EV_KIND_STARTED;
    CHECK(test, !starts_with(&bad));
}

CTEST_SUITE("nodelink_health",
            {"waiting_frames_are_read_before_health_is_judged", t_pause},
            {"a_silent_node_is_reported_suspect", t_silence},
            {"an_idle_head_waits", t_idle},
            {"a_beat_says_what_was_heard", t_beat_content},
            {"a_beat_is_never_stored", t_never_stored},
            {"every_good_frame_is_a_sign_of_life", t_other_signs},
            {"a_flood_of_beats_does_not_hold_the_head", t_flood},
            {"init_refuses_a_missing_part", t_init},
            {"init_refuses_no_node_and_an_unknown_node", t_init_watched},
            {"init_refuses_wrong_kinds", t_init_kinds})
