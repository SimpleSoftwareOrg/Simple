#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodeframe/nodeframe.h"
#include "lib/rt/evcat/evcat.h"

typedef struct nodeframe_head {
    uint32_t length;
    uint16_t entry;
    uint16_t zero;
} nodeframe_head;

_Static_assert(sizeof(nodeframe_head) == NODEFRAME_HEAD_BYTES, "a frame's head is 8 bytes");
_Static_assert(NODEFRAME_HEAD_BYTES + sizeof(nodework_report) + NODEWORK_TRIES_MOST * sizeof(nodework_seen) <= NODEFRAME_MOST_BYTES,
               "the largest report fits a frame");

static nodeframe_rc nodeframe_judge(const nodeframe_body *body) {
    const ev_entry *entry = NULL;
    if (body->entry > NODEFRAME_BEAT) {
        return NODEFRAME_ENTRY;
    }
    entry = nodework_library.entries[body->entry];
    if (evcat_layout(entry, body->bytes, body->len) != EVCAT_VALID || evcat_values(entry, body->bytes, body->len) != EVCAT_VALID) {
        return NODEFRAME_BODY;
    }
    return NODEFRAME_OK;
}

nodeframe_rc nodeframe_write(unsigned char frame[NODEFRAME_MOST_BYTES], uint32_t *len, const nodeframe_body *body) {
    nodeframe_rc judged = nodeframe_judge(body);
    nodeframe_head head = {.entry = body->entry};
    *len = 0;
    if (judged != NODEFRAME_OK) {
        return judged;
    }
    head.length = NODEFRAME_HEAD_BYTES + body->len;
    memcpy(frame, &head, sizeof head);
    memcpy(frame + sizeof head, body->bytes, body->len);
    *len = head.length;
    return NODEFRAME_OK;
}

static nodeframe_rc nodeframe_open(const unsigned char *frame, uint32_t len, nodeframe_head *head) {
    if (len < NODEFRAME_HEAD_BYTES || len > NODEFRAME_MOST_BYTES) {
        return NODEFRAME_LENGTH;
    }
    memcpy(head, frame, sizeof *head);
    if (head->length != len) {
        return NODEFRAME_LENGTH;
    }
    return head->zero == 0u ? NODEFRAME_OK : NODEFRAME_ZERO;
}

nodeframe_rc nodeframe_read(const unsigned char *frame, uint32_t len, nodeframe_body *body) {
    nodeframe_head head = {0};
    nodeframe_body found;
    nodeframe_rc judged = nodeframe_open(frame, len, &head);
    *body = (nodeframe_body){0};
    if (judged != NODEFRAME_OK) {
        return judged;
    }
    found = (nodeframe_body){.bytes = frame + sizeof head, .len = len - NODEFRAME_HEAD_BYTES, .entry = head.entry};
    judged = nodeframe_judge(&found);
    if (judged == NODEFRAME_OK) {
        *body = found;
    }
    return judged;
}
