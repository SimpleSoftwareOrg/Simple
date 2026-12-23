#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(EDITORIAL_FOLLOW_CHANNELS_MAX == EDITORIAL_CHANNELS_MAX, "a follow-up names any channel of the catalog");

static uint8_t picture_online(const posting_content_state *state, const editorial_pub_follow_op *event) {
    uint32_t slot = pc_find_pub(state, event->old_pub_id);
    if (slot != PC_NO_SLOT) return state->pubs[slot].has_picture;
    slot = pc_find_post(state, event->post_id);
    return slot == PC_NO_SLOT ? 0 : state->posts[slot].live_picture;
}

static bool newer_is_live(const posting_content_state *state, const editorial_pub_follow_op *event) {
    for (uint32_t index = 0; index < POSTING_CONTENT_PUBS_CAP; index++) {
        const posting_content_pub *pub = &state->pubs[index];
        if (pub->used == 0 || pub->state != EDITORIAL_PUB_LIVE_STATE || pub->revision <= event->revision) continue;
        if (memcmp(pub->post_id, event->post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static void note_deletion(posting_content_state *state, const editorial_pub_follow_op *event) {
    uint32_t slot = pc_find_post(state, event->post_id);
    if (event->operation != EDITORIAL_FOLLOW_OP_DELETE || slot == PC_NO_SLOT || newer_is_live(state, event)) return;
    state->posts[slot].is_live = 0;
    state->posts[slot].older_live = 0;
}

void posting_content_book_on_follow(void *raw, const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    if (state == NULL) return;
    if (head == NULL || event == NULL || !editorial_pub_follow_op_valid(event, head->len, tail.bytes, tail.len)) {
        pc_bump_unapplied(state);
        return;
    }
    note_deletion(state, event);
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    if (event->operation == EDITORIAL_FOLLOW_OP_EDIT) state->pubs[slot].has_picture = picture_online(state, event);
    posting_book_set_number(&state->pubs[slot], tail.bytes, event->remote_id_bytes);
}
