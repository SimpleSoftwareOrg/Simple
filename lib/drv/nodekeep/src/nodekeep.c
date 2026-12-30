#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodekeep/src/nodekeep_state.h"

static void find_boxes(nodekeep *node) {
    const uint32_t count = node->setup.boxes.list(node->setup.boxes.context, node->keys, NODEKEEP_BOXES);
    for (uint32_t index = 0; index < count && index < NODEKEEP_BOXES && !node->failed; index++) {
        const attemptfile_key *key = &node->keys[index];
        const bool ours = key->cluster == node->setup.cluster && key->epoch == node->setup.epoch;
        if (ours && nodekeep_find(node, key) == NULL) (void)nodekeep_look(node, key);
    }
}

bool nodekeep_open(nodekeep *node, const nodekeep_setup *setup) {
    memset(node, 0, sizeof *node);
    node->setup = *setup;
    node->changed = true;
    nodekeep_load(node);
    if (!node->failed) find_boxes(node);
    nodekeep_find_files(node);
    for (uint32_t index = 0; index < NODEKEEP_TRIES && !node->failed; index++) {
        nodekeep_try *row = &node->tries[index];
        const attemptfile_key key = nodekeep_key(&row->seen.key);
        if (nodekeep_is_idle(row) && attemptfile_is_closed(&node->closed, &key)) nodekeep_drop(node, row);
    }
    return !node->failed;
}

static void hear(nodekeep *node, const nodework_beat *beat) {
    if (beat->starts < node->heard_starts || (beat->starts == node->heard_starts && beat->own_ms <= node->heard_ms)) return;
    if (beat->starts != node->heard_starts) node->changed = true;
    node->heard_starts = beat->starts;
    node->heard_ms = beat->own_ms;
}

bool nodekeep_take(nodekeep *node, const unsigned char *frame, uint32_t len) {
    nodeframe_body body;
    nodework_want want;
    nodework_beat beat;
    if (node->failed || nodeframe_read(frame, len, &body) != NODEFRAME_OK) return !node->failed;
    if (body.entry == NODEFRAME_WANT) {
        memcpy(&want, body.bytes, sizeof want);
        nodekeep_order(node, &want);
    }
    if (body.entry == NODEFRAME_BEAT) {
        memcpy(&beat, body.bytes, sizeof beat);
        hear(node, &beat);
    }
    return !node->failed;
}

static void watch(nodekeep *node, nodekeep_try *row) {
    const attemptfile_key key = nodekeep_key(&row->seen.key);
    const nodekeep_box box = node->setup.boxes.state(node->setup.boxes.context, &key);
    if (box != row->box || (box != NODEKEEP_BOX_STARTING && row->seen.phase == NODEWORK_ACCEPTED)) nodekeep_settle(node, row);
    if (node->failed || !nodekeep_never_ran(row)) return;
    if (row->stopping) {
        (void)nodekeep_deny(node, &key, NODEWORK_STOPPED);
    } else if (attemptfile_is_closed(&node->closed, &key)) {
        nodekeep_drop(node, row);
    }
}

bool nodekeep_turn(nodekeep *node, uint64_t now_ms) {
    for (uint32_t index = 0; index < NODEKEEP_TRIES && !node->failed; index++) {
        nodekeep_try *row = &node->tries[index];
        if (row->seen.phase == NODEWORK_ACCEPTED || row->seen.phase == NODEWORK_RUNNING) watch(node, row);
    }
    if (!node->failed) find_boxes(node);
    if (!node->failed) nodekeep_send_signs(node, now_ms);
    return !node->failed;
}
