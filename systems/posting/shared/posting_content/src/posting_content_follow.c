#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(EDITORIAL_FOLLOW_CHANNELS_MAX == EDITORIAL_CHANNELS_MAX, "a follow-up names any channel of the catalog");

static bool is_change_of_a_message(const posting_content_state *state, uint32_t slot) {
    return slot != PC_NO_SLOT && state->pubs[slot].due_utc == 0 && state->pubs[slot].remote_id_bytes > 0;
}

static uint8_t is_match(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = pc_find_pub(state, pub_id);
    return slot == PC_NO_SLOT ? 0 : state->pubs[slot].is_match;
}

void posting_content_book_on_closed(void *raw, const ev_head *head, const editorial_pub_follow_closed *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    slot = pc_find_pub(state, event->pub_id);
    if (event->reason == EDITORIAL_FOLLOW_CLOSED_TEXT_FITS) return;
    if (event->reason == EDITORIAL_FOLLOW_CLOSED_SUPERSEDED) {
        if (!is_change_of_a_message(state, slot)) return;
    } else {
        if (slot != PC_NO_SLOT) {
            state->pubs[slot].is_closed = 1;
            state->pubs[slot].is_refused = event->reason == EDITORIAL_FOLLOW_CLOSED_NOT_THIS ? 1u : 0u;
        }
        posting_book_note_told_gone(state->posts, event->post_id);
    }
    posting_book_take_offline(state->posts, state->pubs, event->post_id, slot == PC_NO_SLOT ? 0 : state->pubs[slot].revision);
}

void posting_content_book_on_follow(void *raw, const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    if (state == NULL) return;
    if (head == NULL || event == NULL || !editorial_pub_follow_op_valid(event, head->len, tail.bytes, tail.len)) {
        pc_bump_unapplied(state);
        return;
    }
    if (event->operation == EDITORIAL_FOLLOW_OP_DELETE) {
        posting_book_take_offline(state->posts, state->pubs, event->post_id, event->revision);
    }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    if (event->operation == EDITORIAL_FOLLOW_OP_EDIT) {
        state->pubs[slot].has_picture = posting_book_picture_online(state->posts, state->pubs, event->old_pub_id, event->post_id);
        state->pubs[slot].is_match = is_match(state, event->old_pub_id);
        state->pubs[slot].was_match |= state->pubs[slot].is_match;
    }
    posting_book_set_number(&state->pubs[slot], tail.bytes, event->remote_id_bytes);
}
