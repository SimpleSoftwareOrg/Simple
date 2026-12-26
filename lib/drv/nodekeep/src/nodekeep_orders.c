#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodekeep/src/nodekeep_state.h"

nodekeep_try *nodekeep_deny(nodekeep *node, const attemptfile_key *key, uint8_t reason) {
    const bool closed = nodekeep_close(node, key);
    nodekeep_try *row = nodekeep_look(node, key);
    if (closed && !node->failed && nodekeep_never_ran(row)) {
        nodekeep_send_refused(node, key, reason);
        nodekeep_drop(node, row);
    }
    return row;
}

static bool is_other_work(const nodekeep_try *row, const nodework_want *want) {
    static const uint8_t unknown[NODEWORK_DIGEST_BYTES];
    if (memcmp(row->seen.spec_digest, unknown, sizeof unknown) == 0 || memcmp(want->spec_digest, unknown, sizeof unknown) == 0) return false;
    return memcmp(row->seen.spec_digest, want->spec_digest, sizeof unknown) != 0;
}

static void start(nodekeep *node, nodekeep_try *row) {
    const nodekeep_boxes *boxes = &node->setup.boxes;
    const attemptfile_key key = nodekeep_key(&row->seen.key);
    nodekeep_found found;
    nodekeep_read(node, &key, &found);
    row->stopping = false;
    if (!node->failed && boxes->start(boxes->context, &found.spec)) row->box = NODEKEEP_BOX_STARTING;
}

static void run(nodekeep *node, const nodework_want *want) {
    const attemptfile_key key = nodekeep_key(&want->key);
    nodekeep_try *row = nodekeep_look(node, &key);
    if (node->failed) return;
    if (row->seen.phase != NODEKEEP_NOTHING && is_other_work(row, want)) {
        nodekeep_send_refused(node, &key, NODEWORK_OTHER_WORK);
    } else if (!nodekeep_never_ran(row)) {
        return;
    } else if (attemptfile_is_closed(&node->closed, &key)) {
        (void)nodekeep_deny(node, &key, NODEWORK_CLOSED);
    } else if (row->seen.phase == NODEWORK_ACCEPTED) {
        start(node, row);
    } else if (!nodekeep_has_room(node, row, &want->demand)) {
        (void)nodekeep_deny(node, &key, NODEWORK_NO_ROOM);
    } else if (nodekeep_store_spec(node, want)) {
        nodekeep_settle(node, row);
        if (nodekeep_is_idle(row)) start(node, row);
    }
}

static void stop(nodekeep *node, const attemptfile_key *key) {
    nodekeep_try *row = nodekeep_look(node, key);
    if (!node->failed && nodekeep_never_ran(row)) row = nodekeep_deny(node, key, NODEWORK_STOPPED);
    if (node->failed || row->box == NODEKEEP_BOX_GONE || row->seen.phase == NODEWORK_ENDED) return;
    row->stopping = true;
    node->setup.boxes.stop(node->setup.boxes.context, key);
}

static void forget(nodekeep *node, const attemptfile_key *key) {
    nodekeep_try *row = nodekeep_look(node, key);
    const bool over = row->seen.phase == NODEKEEP_NOTHING || row->seen.phase == NODEWORK_ENDED;
    if (!node->failed && over && nodekeep_close(node, key)) nodekeep_drop(node, row);
}

void nodekeep_order(nodekeep *node, const nodework_want *want) {
    const attemptfile_key key = nodekeep_key(&want->key);
    if (want->node != node->setup.node || key.cluster != node->setup.cluster || key.epoch != node->setup.epoch) return;
    if (want->verb == NODEWORK_RUN && want->wall_limit_ms != 0u) run(node, want);
    if (want->verb == NODEWORK_STOP) stop(node, &key);
    if (want->verb == NODEWORK_FORGET) forget(node, &key);
}
