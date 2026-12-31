#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodekeep/src/nodekeep_state.h"

_Static_assert(NODEKEEP_REPORT_BYTES == sizeof(nodework_report) + NODEKEEP_TRIES * sizeof(nodework_seen), "a report of all tries");

static bool send(nodekeep *node, const nodeframe_body *body) {
    const nodekeep_line *line = &node->setup.line;
    uint32_t len = 0;
    return nodeframe_write(node->frame, &len, body) == NODEFRAME_OK && line->send(line->context, node->frame, len);
}

static void note_unsent(nodekeep *node, bool sent) {
    if (!sent && node->unsent < UINT64_MAX) node->unsent++;
}

void nodekeep_send_refused(nodekeep *node, const attemptfile_key *key, uint8_t reason) {
    const nodework_refused refused = {.key = {key->seq, key->cluster, key->epoch}, .node = node->setup.node, .reason = reason};
    note_unsent(node, send(node, &(nodeframe_body){(const unsigned char *)&refused, sizeof refused, NODEFRAME_REFUSED}));
}

static void send_beat(nodekeep *node, uint64_t now_ms) {
    const nodework_beat beat = {.boot = node->setup.boot, .starts = node->starts, .own_ms = now_ms, .heard_ms = node->heard_ms,
                                .heard_starts = node->heard_starts, .node = node->setup.node};
    note_unsent(node, send(node, &(nodeframe_body){(const unsigned char *)&beat, sizeof beat, NODEFRAME_BEAT}));
}

static bool send_report(nodekeep *node) {
    nodework_report head = {.boot = node->setup.boot, .starts = node->starts, .size = node->setup.size, .node = node->setup.node};
    const uint32_t one = sizeof(nodework_seen);
    uint32_t bytes = sizeof head;
    bool sent;
    node->reports++;
    head.number = node->reports;
    for (uint32_t index = 0; index < NODEKEEP_TRIES; index++) {
        const nodework_seen *seen = &node->tries[index].seen;
        if (seen->phase == NODEKEEP_NOTHING) continue;
        memcpy(node->report + bytes, seen, one);
        bytes += one;
        head.count++;
    }
    memcpy(node->report, &head, sizeof head);
    sent = send(node, &(nodeframe_body){node->report, bytes, NODEFRAME_REPORT});
    note_unsent(node, sent);
    return sent;
}

void nodekeep_send_signs(nodekeep *node, uint64_t now_ms) {
    if (now_ms >= node->beat_at_ms) {
        send_beat(node, now_ms);
        node->beat_at_ms = now_ms + NODEKEEP_BEAT_MS;
    }
    if (node->changed || now_ms >= node->report_at_ms) {
        node->changed = !send_report(node);
        node->report_at_ms = now_ms + NODEKEEP_REPORT_MS;
    }
}
