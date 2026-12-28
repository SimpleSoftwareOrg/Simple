#include "systems/posting/shared/post_nights/post_nights_fold.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert((int)EDITORIAL_POST_NAMES_MOST == (int)POST_NIGHTS_MOST, "a row has a place for each night of a call");

void posting_content_book_on_names(void *raw, const ev_head *head, const editorial_post_names_set *event) {
    posting_content_state *state = raw;
    const post_nights_fact fact = {.post_id = event->post_id, .event_ids = event->event_ids, .now_utc = pc_seconds_of(head->time_us), .count = event->count};
    if (!post_nights_take(&state->names, &state->times, &fact)) pc_bump_unapplied(state);
}

post_week_named posting_content_named_why(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const post_week_source week = {.events = state->events, .times = &state->times, .names = &state->names};
    return post_week_named_why(&week, post_id);
}
