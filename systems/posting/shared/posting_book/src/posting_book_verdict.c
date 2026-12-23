#include "systems/posting/shared/posting_book/posting_book_verdict.h"

#include <string.h>

_Static_assert(POSTING_BOOK_HASH_BYTES == 2 * POSTING_BOOK_AROUND_BYTES, "a hash is the text's half and the half around it");

static bool may_approve_again(const posting_book_post *post) {
    if (post->state != POSTING_BOOK_POST_STALE) return false;
    return post->lost_why == POSTING_APPROVAL_SETUP_CHANGED || post->lost_why == POSTING_APPROVAL_NO_ROUTE ||
           post->lost_why == POSTING_APPROVAL_OLD_CAME;
}

static bool covers_what_is_now(const posting_book_post *post, const posting_content_approval *found) {
    if (found->has_hash == 0 || memcmp(found->hash, post->approved_hash, sizeof found->hash) != 0) return false;
    return memcmp(found->around, post->approved_around, sizeof found->around) == 0;
}

uint8_t posting_book_edit_why(const posting_book_post *post, const posting_content_approval *found) {
    bool live_state = post->state == POSTING_BOOK_POST_APPROVED || post->state == POSTING_BOOK_POST_SCHEDULED;
    if (post->has_approval == 0 || !live_state) return POSTING_APPROVAL_NOT_APPROVED;
    if (post->approval_form == PC_FORM_OLD) return POSTING_APPROVAL_OLD_FORM;
    if (memcmp(&found->approved, &found->current, sizeof found->current) != 0) return POSTING_APPROVAL_BUTTON_CHANGED;
    if (covers_what_is_now(post, found)) return POSTING_APPROVAL_OK;
    return found->event_why != POSTING_APPROVAL_OK ? found->event_why : POSTING_APPROVAL_CONTENT_CHANGED;
}

void posting_book_shown_hash(const posting_content_approval *found, uint8_t out[POSTING_BOOK_HASH_BYTES]) {
    memcpy(out, found->hash, POSTING_BOOK_AROUND_BYTES);
    memcpy(out + POSTING_BOOK_AROUND_BYTES, found->around, POSTING_BOOK_AROUND_BYTES);
    if (found->edits_live == 0) return;
    for (uint32_t index = POSTING_BOOK_AROUND_BYTES; index < POSTING_BOOK_HASH_BYTES; index++) out[index] ^= UINT8_MAX;
}

int64_t posting_book_start_of(const posting_content_approval *found) {
    return found->event_start_utc != 0 ? found->event_start_utc : found->written_start_utc;
}

void posting_book_note_post(const posting_book_post *post, bool can_edit, posting_content_approval *dest) {
    memset(dest, 0, sizeof *dest);
    dest->revision = post->revision;
    dest->written_start_utc = post->event_start_utc;
    dest->approved = post->approved_button;
    dest->button_known = post->button_known;
    dest->lost_why = post->lost_why;
    dest->earlier_why = post->earlier_why;
    dest->approve_again = may_approve_again(post) ? 1u : 0u;
    dest->older_live = post->older_live;
    dest->is_live = post->is_live;
    dest->live_picture = post->live_picture;
    dest->can_edit = can_edit ? 1u : 0u;
    if (post->approval_form == PC_FORM_EDIT) dest->for_edit = POSTING_CONTENT_EDIT_WITH_EVENT;
    if (post->approval_form == PC_FORM_EDIT_WITHOUT_EVENT) dest->for_edit = POSTING_CONTENT_EDIT_WITHOUT_EVENT;
}

posting_route_pictures posting_book_pictures_kind(const posting_book_post *post) {
    if (post->image_count == 0) return POSTING_ROUTE_PICTURES_NONE;
    return posting_approval_has_no_event(post->event_id) ? POSTING_ROUTE_PICTURES_OWN : POSTING_ROUTE_PICTURES_CALENDAR;
}

bool posting_book_waits_to_go(const posting_book_post *post) {
    return post->used != 0 && post->has_approval != 0 && post->approval_form == PC_FORM_SEND && post->is_live == 0;
}

bool posting_book_event_is_pinned(const posting_book_post *posts, const uint8_t event_id[POSTING_BOOK_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_BOOK_POSTS; idx++) {
        const posting_book_post *post = &posts[idx];
        if (post->used != 0 && memcmp(post->event_id, event_id, POSTING_BOOK_ID_BYTES) == 0) return true;
    }
    return false;
}
