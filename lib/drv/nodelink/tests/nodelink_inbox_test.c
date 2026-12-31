#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/nodelink/tests/kit.h"

enum { STEADY_MS = 10000, STUCK_SECONDS = 20, REPORTS = 12 };

static void check_reports(ctest_t *test, uint32_t count) {
    CHECK_EQ_U64(test, link_seen()->reports, count);
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, link_seen()->numbers[index], index + 1u);
    }
}

static void turn_without_host(void) {
    const drv port = nodelink_driver(&kit.link);
    const drv_turn turn = {.starts = evhost_starts(&kit.host)};
    link_pass(1000);
    port.ops->turn(port.self, &turn);
}

static void t_full(ctest_t *test) {
    drv port;
    nodelink_kit_reset();
    kit_live(3);
    CHECK(test, nodelink_kit_start());
    CHECK(test, kit_run_until(STEADY_MS));
    CHECK_EQ_U64(test, kit_changes(NODEWORK_HEALTHY), 3u);
    for (uint32_t count = 0; count < REPORTS; count++) {
        kit_queue_report(1);
    }
    kit.nodes[0].beats = 0;
    for (uint32_t second = 0; second < STUCK_SECONDS; second++) {
        turn_without_host();
    }
    port = nodelink_driver(&kit.link);
    CHECK(test, evhost_is_open(&kit.host));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 0u);
    CHECK_EQ_U64(test, link_seen()->reports, 0u);
    CHECK(test, kit.queue_count > REPORTS - KIT_INBOX_INPUTS - 1u);
    CHECK_EQ_U64(test, kit.nodes[0].beats, STUCK_SECONDS * 1000u / NODELINK_BEAT_MS);
    CHECK(test, kit_run_until(kit_now() + STEADY_MS));
    check_reports(test, REPORTS);
    CHECK_EQ_U64(test, link_seen()->changes, 3u);
}

static void queue_largest(uint32_t number, nodework_seen *tries) {
    static struct {
        nodework_report report;
        nodework_seen seen[NODEWORK_TRIES_MOST];
    } full;
    memset(&full, 0, sizeof full);
    full.report = (nodework_report){.number = number, .node = 1, .count = NODEWORK_TRIES_MOST};
    for (uint32_t index = 0; index < NODEWORK_TRIES_MOST; index++) {
        full.seen[index].key = (nodework_key){.seq = number * 100u + index, .cluster = 1, .epoch = 1};
        full.seen[index].phase = NODEWORK_RUNNING;
        memset(full.seen[index].result_digest, (int)(number + index), NODEWORK_DIGEST_BYTES);
    }
    memcpy(tries, full.seen, sizeof full.seen);
    kit_queue_body(&(nodeframe_body){(const unsigned char *)&full, sizeof full, NODEFRAME_REPORT});
}

static void t_largest(ctest_t *test) {
    static nodework_seen tries[REPORTS * NODEWORK_TRIES_MOST];
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    for (uint32_t index = 0; index < REPORTS; index++) {
        queue_largest(index + 1u, &tries[(size_t)index * NODEWORK_TRIES_MOST]);
    }
    CHECK(test, nodelink_kit_turn());
    CHECK(test, drv_inlet_holding(&kit.link.inlet));
    CHECK_EQ_U64(test, kit.link.inlet.held_len, 3136u);
    CHECK(test, kit_run_until(kit_now() + STEADY_MS));
    check_reports(test, REPORTS);
    CHECK_EQ_U64(test, link_seen()->tries, REPORTS * NODEWORK_TRIES_MOST);
    CHECK_EQ_MEM(test, link_seen()->seen, sizeof tries, tries, sizeof tries);
}

static bool leave_free(uint64_t bytes) {
    uint64_t free_bytes = 0;
    simfs_fault_t fault = {SIMFS_FAULT_NO_SPACE, 0};
    if (simfs_free_bytes(&kit.files, &free_bytes) != PORTS_KFS_OK) {
        return false;
    }
    fault.arg = KIT_DATA_BYTES - free_bytes + bytes;
    return simfs_fault(&kit.files, &fault);
}

static void t_low_space(ctest_t *test) {
    const simfs_fault_t none = {SIMFS_FAULT_NONE, 0};
    nodelink_kit_reset();
    kit_live(3);
    CHECK(test, nodelink_kit_start());
    CHECK(test, kit_run_until(STEADY_MS));
    CHECK(test, leave_free(100));
    for (uint32_t count = 0; count < REPORTS; count++) {
        kit_queue_report(1);
    }
    for (uint32_t second = 0; second < STUCK_SECONDS; second++) {
        link_pass(1000);
        CHECK(test, drvloop_turn(&kit.loop) == DRVLOOP_LOW_SPACE);
    }
    CHECK_EQ_U64(test, link_seen()->reports, 0u);
    CHECK(test, simfs_fault(&kit.files, &none));
    CHECK(test, drvloop_turn(&kit.loop) == DRVLOOP_OK);
    CHECK(test, kit_run_until(kit_now() + STEADY_MS));
    check_reports(test, REPORTS);
    CHECK_EQ_U64(test, link_seen()->changes, 3u);
}

static void t_many_changes(ctest_t *test) {
    nodelink_kit_reset();
    kit_live(KIT_NODES);
    CHECK(test, nodelink_kit_start());
    CHECK(test, kit_run_until(STEADY_MS));
    CHECK_EQ_U64(test, link_seen()->changes, KIT_NODES);
    for (uint16_t node = 0; node < KIT_NODES; node++) {
        CHECK_EQ_U64(test, link_seen()->changed[node].node, node);
        CHECK_EQ_U64(test, link_seen()->changed[node].health, NODEWORK_HEALTHY);
    }
}

static void t_refused(ctest_t *test) {
    const nodework_refused refused = {.key = {.seq = 6, .cluster = 1, .epoch = 1}, .node = 1, .reason = NODEWORK_STOPPED};
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    kit_queue_body(&(nodeframe_body){(const unsigned char *)&refused, sizeof refused, NODEFRAME_REFUSED});
    CHECK(test, nodelink_kit_turn());
    CHECK_EQ_U64(test, link_seen()->refused, 1u);
    CHECK_EQ_MEM(test, &link_seen()->last_refused, sizeof refused, &refused, sizeof refused);
}

static void t_other_frames(ctest_t *test) {
    const nodework_want want = {.key = {.seq = 6, .cluster = 1, .epoch = 1}, .verb = NODEWORK_STOP};
    uint64_t next;
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    next = evhost_next_seq(&kit.host, KIT_SYSTEM);
    kit_queue_report(1);
    kit.queue[0].bytes[6] = 1;
    kit_queue_report(1);
    kit.queue[1].len = NODEFRAME_MOST_BYTES + 1;
    kit_queue_body(&(nodeframe_body){(const unsigned char *)&want, sizeof want, NODEFRAME_WANT});
    CHECK(test, nodelink_kit_turn());
    CHECK_EQ_U64(test, kit.queue_count, 0u);
    CHECK_EQ_U64(test, kit.sent_count, 0u);
    CHECK_EQ_U64(test, evhost_next_seq(&kit.host, KIT_SYSTEM), next);
}

CTEST_SUITE("nodelink_inbox",
            {"a_full_inbox_loses_no_report", t_full},
            {"a_full_inbox_loses_no_try_of_the_largest_reports", t_largest},
            {"a_full_disk_loses_no_report", t_low_space},
            {"many_changes_at_once_are_all_stored", t_many_changes},
            {"a_refused_try_reaches_the_host", t_refused},
            {"a_bad_frame_and_an_order_from_a_node_are_dropped", t_other_frames})
