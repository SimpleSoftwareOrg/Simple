#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static bool follow_meta_valid(const editorial_pub_follow_op *event) {
    if (event->revision == 0 || event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->operation != EDITORIAL_FOLLOW_OP_EDIT && event->operation != EDITORIAL_FOLLOW_OP_DELETE) return false;
    return pc_all_zero(event->reserved, sizeof event->reserved);
}

static bool follow_tail_valid(const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail) {
    uint32_t total = (uint32_t)event->remote_id_bytes;
    if (total > EDITORIAL_PUB_FOLLOW_REMOTE_MAX || head->len != sizeof *event + total) return false;
    if (tail.len != total || (total > 0 && tail.bytes == NULL)) return false;
    return true;
}

static bool follow_op_valid(const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail) {
    if (head == NULL || event == NULL || !follow_meta_valid(event)) return false;
    return follow_tail_valid(head, event, tail) && !pc_all_zero(event->pub_id, EDITORIAL_ID_BYTES) &&
           !pc_all_zero(event->old_pub_id, EDITORIAL_ID_BYTES) && !pc_all_zero(event->post_id, EDITORIAL_ID_BYTES);
}

static uint8_t picture_online(const posting_content_state *state, const editorial_pub_follow_op *event) {
    uint32_t slot = pc_find_pub(state, event->old_pub_id);
    if (slot != PC_NO_SLOT) return state->pubs[slot].has_picture;
    slot = pc_find_post(state, event->post_id);
    return slot == PC_NO_SLOT ? 0 : state->posts[slot].live_picture;
}

void posting_content_book_on_follow(void *raw, const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    if (state == NULL || !follow_op_valid(head, event, tail)) {
        if (state != NULL && state->unapplied < UINT32_MAX) state->unapplied += 1u;
        return;
    }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT || event->remote_id_bytes > EDITORIAL_REMOTE_ID_MAX) return;
    if (event->operation == EDITORIAL_FOLLOW_OP_EDIT) state->pubs[slot].has_picture = picture_online(state, event);
    memset(state->pubs[slot].remote_id, 0, sizeof state->pubs[slot].remote_id);
    state->pubs[slot].remote_id_bytes = event->remote_id_bytes;
    if (event->remote_id_bytes > 0) memcpy(state->pubs[slot].remote_id, tail.bytes, event->remote_id_bytes);
}
