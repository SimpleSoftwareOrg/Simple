#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodekeep/tests/nodekeep_kit.h"

static void on_report(kit *bench, const nodeframe_body *body) {
    memset(bench->seen, 0, sizeof bench->seen);
    memcpy(&bench->head, body->bytes, sizeof bench->head);
    memcpy(bench->seen, body->bytes + sizeof bench->head, body->len - sizeof bench->head);
    bench->reports++;
}

static bool on_frame(void *context, const unsigned char *frame, uint32_t len) {
    kit *bench = context;
    nodeframe_body body;
    if (bench->line_down) return false;
    if (nodeframe_read(frame, len, &body) != NODEFRAME_OK || body.entry == NODEFRAME_WANT) bench->bad_frames++;
    if (body.entry == NODEFRAME_REPORT && body.len >= sizeof bench->head) on_report(bench, &body);
    if (body.entry == NODEFRAME_REFUSED) {
        memcpy(&bench->refused, body.bytes, sizeof bench->refused);
        bench->refusals++;
    }
    if (body.entry == NODEFRAME_BEAT) {
        memcpy(&bench->beat, body.bytes, sizeof bench->beat);
        bench->beats++;
    }
    return true;
}

bool nodekeep_kit_restart(kit *bench) {
    const nodekeep_setup setup = {
        .files = simfs_port(&bench->place.machine.disk), .boxes = world_port(&bench->place), .line = {bench, on_frame},
        .size = {.memory_bytes = KIT_MEMORY, .disk_bytes = KIT_MEMORY, .network_bytes = KIT_MEMORY, .cpu_milli = KIT_MEMORY,
                 .disk_operations = KIT_MEMORY},
        .boot = bench->place.machine.boot, .cluster = WORLD_CLUSTER, .epoch = WORLD_EPOCH, .node = KIT_NODE};
    return nodekeep_open(&bench->node, &setup);
}

bool kit_reboot(kit *bench) {
    return world_reboot(&bench->place) && nodekeep_kit_restart(bench);
}

bool nodekeep_kit_open(kit *bench) {
    memset(bench, 0, sizeof *bench);
    bench->want = (nodework_want){.demand = {.memory_bytes = 1}, .wall_limit_ms = KIT_WALL_MS, .node = KIT_NODE, .spec_digest = {1}};
    return world_open(&bench->place) && nodekeep_kit_restart(bench);
}

bool kit_pass(kit *bench, uint64_t milliseconds) {
    world_advance(&bench->place, milliseconds);
    return nodekeep_turn(&bench->node, bench->place.boxes.now_ms);
}

bool kit_send_want(kit *bench, const nodework_want *want) {
    uint32_t len = 0;
    const nodeframe_body body = {(const unsigned char *)want, sizeof *want, NODEFRAME_WANT};
    return nodeframe_write(bench->frame, &len, &body) == NODEFRAME_OK && nodekeep_take(&bench->node, bench->frame, len);
}

bool kit_order(kit *bench, uint8_t verb, uint64_t seq) {
    nodework_want want = bench->want;
    want.key = (nodework_key){seq, WORLD_CLUSTER, WORLD_EPOCH};
    want.job = seq;
    want.verb = verb;
    return kit_send_want(bench, &want);
}

bool kit_head_beat(kit *bench, uint64_t starts, uint64_t own_ms) {
    uint32_t len = 0;
    const nodework_beat beat = {.boot = 1, .starts = starts, .own_ms = own_ms};
    const nodeframe_body body = {(const unsigned char *)&beat, sizeof beat, NODEFRAME_BEAT};
    return nodeframe_write(bench->frame, &len, &body) == NODEFRAME_OK && nodekeep_take(&bench->node, bench->frame, len);
}

nodework_seen kit_seen(const kit *bench, uint64_t seq) {
    nodework_seen seen = {0};
    for (uint32_t index = 0; index < bench->head.count; index++) {
        if (bench->seen[index].key.seq == seq) seen = bench->seen[index];
    }
    return seen;
}

bool kit_shows(const kit *bench, uint64_t seq, uint8_t phase, uint8_t cause) {
    const nodework_seen seen = kit_seen(bench, seq);
    return seen.phase == phase && seen.cause == cause;
}

bool kit_refused(const kit *bench, uint32_t refusals, uint64_t seq, uint8_t reason) {
    return bench->refusals == refusals && bench->refused.key.seq == seq && bench->refused.reason == reason &&
           bench->refused.node == KIT_NODE;
}

uint32_t kit_begun(const kit *bench, uint64_t seq) {
    return bench->place.lives[seq % WORLD_KEYS].begun;
}
