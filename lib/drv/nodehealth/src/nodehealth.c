#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/nodehealth/nodehealth.h"

static bool nodehealth_watches(const nodehealth *health, uint16_t node) {
    return node < NODEHEALTH_NODES && (health->watched >> node & 1u) != 0u;
}

static uint64_t nodehealth_age(uint64_t then_ms, uint64_t now_ms) {
    return now_ms > then_ms ? now_ms - then_ms : 0u;
}

static uint64_t nodehealth_moved(uint64_t then_ms, uint64_t shift_ms, uint64_t now_ms) {
    return nodehealth_age(then_ms, now_ms) > shift_ms ? then_ms + shift_ms : now_ms;
}

static void nodehealth_forgive(nodehealth *health, uint64_t shift_ms, uint64_t now_ms) {
    for (uint16_t node = 0; node < NODEHEALTH_NODES; node++) {
        nodehealth_node *row = &health->nodes[node];
        row->heard_ms = nodehealth_moved(row->heard_ms, shift_ms, now_ms);
        row->echo_ms = nodehealth_moved(row->echo_ms, shift_ms, now_ms);
    }
}

static uint8_t nodehealth_judge(const nodehealth_node *row, uint64_t now_ms) {
    uint64_t silent_ms = nodehealth_age(row->heard_ms, now_ms);
    if (silent_ms >= NODEHEALTH_AWAY_MS) {
        return NODEWORK_AWAY;
    }
    if (silent_ms >= NODEHEALTH_SUSPECT_MS || !row->echoed || nodehealth_age(row->echo_ms, now_ms) > NODEHEALTH_SUSPECT_MS) {
        return NODEWORK_SUSPECT;
    }
    return NODEWORK_HEALTHY;
}

bool nodehealth_init(nodehealth *health, uint32_t watched, uint64_t starts, uint64_t now_ms) {
    bool good = starts != 0u && watched != 0u && watched >> NODEHEALTH_NODES == 0u;
    *health = (nodehealth){.starts = starts, .turned_ms = now_ms, .watched = good ? watched : 0u};
    for (uint16_t node = 0; node < NODEHEALTH_NODES; node++) {
        health->nodes[node] = (nodehealth_node){.heard_ms = now_ms, .health = NODEWORK_SUSPECT};
    }
    return good;
}

void nodehealth_heard(nodehealth *health, const nodehealth_sign *sign, uint64_t now_ms) {
    nodehealth_node *row;
    if (!nodehealth_watches(health, sign->node)) {
        return;
    }
    row = &health->nodes[sign->node];
    row->heard_ms = now_ms;
    if (sign->echo_starts != health->starts || sign->echo_ms > now_ms) {
        return;
    }
    if (sign->echo_ms > row->echo_ms) {
        row->echo_ms = sign->echo_ms;
    }
    row->echoed = true;
}

uint32_t nodehealth_turn(nodehealth *health, uint64_t now_ms, nodework_node_changed *changes, uint32_t capacity) {
    uint64_t gap_ms = nodehealth_age(health->turned_ms, now_ms);
    uint32_t count = 0;
    if (gap_ms > NODEHEALTH_PAUSE_MS) {
        nodehealth_forgive(health, gap_ms - NODEHEALTH_TURN_MS, now_ms);
    }
    health->turned_ms = now_ms;
    for (uint16_t node = 0; node < NODEHEALTH_NODES && count < capacity; node++) {
        nodehealth_node *row = &health->nodes[node];
        uint8_t judged = nodehealth_judge(row, now_ms);
        if (nodehealth_watches(health, node) && judged != row->health) {
            row->health = judged;
            changes[count] = (nodework_node_changed){.node = node, .health = judged};
            count++;
        }
    }
    return count;
}
