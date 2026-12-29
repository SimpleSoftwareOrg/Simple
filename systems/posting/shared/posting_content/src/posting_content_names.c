#include "systems/posting/shared/post_nights/post_nights_fold.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert((int)EDITORIAL_POST_NAMES_MOST == (int)POST_NIGHTS_MOST, "a row has a place for each night of a call");

static post_nights_use pc_use_of(const posting_content_post *post) {
    if (post->state == EDITORIAL_POST_WITHDRAWN_STATE || post->state == EDITORIAL_POST_REJECTED_STATE || post->is_live != 0) return POST_NIGHTS_FINISHED;
    return post->state == EDITORIAL_POST_DRAFT ? POST_NIGHTS_DRAFT : POST_NIGHTS_WAITS;
}

void pc_note_use(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = pc_find_post(state, post_id);
    if (slot != PC_NO_SLOT) post_nights_note_use(&state->names, post_id, pc_use_of(&state->posts[slot]));
}

static void pc_note_names(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], posting_book_names names) {
    const uint32_t slot = pc_find_post(state, post_id);
    if (slot != PC_NO_SLOT) state->posts[slot].names_lost = (uint8_t)names;
}

void posting_content_book_on_names(void *raw, const ev_head *head, const editorial_post_names_set *event) {
    posting_content_state *state = raw;
    const post_nights_fact fact = {.post_id = event->post_id, .event_ids = event->event_ids, .now_utc = pc_seconds_of(head->time_us), .count = event->count};
    uint8_t given_up[EDITORIAL_ID_BYTES];
    const bool is_taken = post_nights_takes_from(&state->names, &fact, given_up);
    const bool is_over = is_taken && post_nights_is_over(post_nights_find(&state->names, given_up), fact.now_utc);
    if (!post_nights_take(&state->names, &state->times, &fact)) {
        pc_bump_unapplied(state);
        return;
    }
    pc_note_names(state, event->post_id, POSTING_BOOK_NAMES_KEPT);
    pc_note_use(state, event->post_id);
    if (is_taken) pc_note_names(state, given_up, is_over ? POSTING_BOOK_NAMES_OVER : POSTING_BOOK_NAMES_UNKNOWN);
}

posting_book_names posting_content_names_lost(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    return slot == PC_NO_SLOT ? POSTING_BOOK_NAMES_KEPT : (posting_book_names)state->posts[slot].names_lost;
}

post_week_named posting_content_named_why(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (posting_content_names_lost(state, post_id) == POSTING_BOOK_NAMES_UNKNOWN) return (post_week_named){.why = POSTING_APPROVAL_EVENT_UNKNOWN};
    const post_week_source week = {.events = state->events, .times = &state->times, .names = &state->names};
    return post_week_named_why(&week, post_id);
}
