#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(EDITORIAL_FOLLOW_CHANNELS_MAX == EDITORIAL_CHANNELS_MAX, "a follow-up names any channel of the catalog");

static bool is_change_of_a_message(const posting_content_state *state, uint32_t slot) {
    return slot != PC_NO_SLOT && state->pubs[slot].due_utc == 0 && state->pubs[slot].remote_id_bytes > 0;
}

void posting_content_book_on_closed(void *raw, const ev_head *head, const editorial_pub_follow_closed *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    slot = pc_find_pub(state, event->pub_id);
    if (event->reason != EDITORIAL_FOLLOW_CLOSED_WITHDRAWN) {
        posting_book_note_replaced(state->pubs, event->pub_id);
        if (is_change_of_a_message(state, slot)) posting_book_still_leaving(state->posts, event->post_id);
        return;
    }
    if (slot != PC_NO_SLOT) state->pubs[slot].is_closed = 1;
    posting_book_note_told_gone(state->posts, event->post_id);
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
        posting_book_note_leaving(state->posts, state->pubs, &(posting_book_send){.post_id = event->post_id, .revision = event->revision});
    }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    if (event->operation == EDITORIAL_FOLLOW_OP_DELETE) posting_book_note_deletion(&state->pubs[slot], POSTING_BOOK_DELETION_RUNS);
    if (event->operation == EDITORIAL_FOLLOW_OP_EDIT) {
        state->pubs[slot].has_picture = posting_book_picture_online(state->posts, state->pubs, event->old_pub_id, event->post_id);
    }
    posting_book_set_number(&state->pubs[slot], tail.bytes, event->remote_id_bytes);
}

static bool leaves_deletion_to_a_person(uint8_t reason) {
    return reason == EDITORIAL_FOLLOW_ALERT_PERSON || reason == EDITORIAL_FOLLOW_ALERT_PLACE_MOVED ||
           reason == EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE;
}

void posting_content_book_on_alert(void *raw, const ev_head *head, const editorial_pub_follow_alert *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    bool was_possible;
    (void)head;
    if (!pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT || !leaves_deletion_to_a_person(event->reason)) return;
    was_possible = event->reason == EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE || pc_channel_has(state, event->channel, EDITORIAL_CHAN_CAN_DELETE);
    posting_book_note_deletion(&state->pubs[slot], was_possible ? POSTING_BOOK_DELETION_REFUSED : POSTING_BOOK_DELETION_NOT_POSSIBLE);
}
