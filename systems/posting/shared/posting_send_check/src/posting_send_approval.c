#include <string.h>

#include "systems/posting/shared/posting_send_check/src/posting_send_steps.h"

static void pc_begin_approval(posting_book_post *post) {
    memset(post->approved_around, 0, sizeof post->approved_around);
    memset(&post->approved_button, 0, sizeof post->approved_button);
    post->approval_form = PC_FORM_OLD;
    post->button_known = 0;
    post->lost_why = 0;
    post->week_events = (posting_book_seats){{0}};
}

static void keep_setup(posting_book_post *post, const posting_content_approval *found, const posting_route_counts *counts) {
    memset(&post->setup, 0, sizeof post->setup);
    post->setup.route = found->route;
    post->setup.counts = *counts;
}

__attribute__((noinline)) static posting_book_seats pc_agreed_nights(const posting_send_facts *facts, const posting_book_post *post) {
    const post_week_source week = {.events = facts->events, .times = facts->times, .names = facts->names, .zone = facts->zone};
    return post_week_agreed(&week, post);
}

bool posting_send_take_approval(const posting_send_facts *facts, posting_book_post *post, const uint8_t hash[POSTING_BOOK_HASH_BYTES]) {
    posting_content_approval found;
    posting_send_judge(facts, post, &found);
    pc_begin_approval(post);
    memcpy(post->approved_hash, hash, POSTING_BOOK_HASH_BYTES);
    post->has_approval = 1;
    posting_send_keep_hash(facts, post);
    post->state = POSTING_BOOK_POST_APPROVED;
    if (found.has_hash == 0 || memcmp(found.hash, hash, POSTING_BOOK_HASH_BYTES) != 0) return false;
    post->approval_form = posting_send_replaces_live(&found) ? PC_FORM_EDIT : PC_FORM_SEND;
    if (found.event_why != POSTING_APPROVAL_OK) post->approval_form = PC_FORM_EDIT_WITHOUT_EVENT;
    memcpy(post->approved_around, found.around, sizeof post->approved_around);
    post->approved_button = found.current;
    post->button_known = 1;
    keep_setup(post, &found, &facts->counts);
    post->week_events = pc_agreed_nights(facts, post);
    return posting_send_replaces_live(&found);
}

static uint8_t pc_lost_why(const posting_send_facts *facts, const posting_book_post *post, const posting_content_approval *found, uint8_t new_state) {
    if (post->approval_form > PC_FORM_SEND) return found->edit_why;
    if (new_state == POSTING_BOOK_POST_STALE && post->is_live != 0 && found->send_why == POSTING_APPROVAL_OK) return posting_send_new_why(facts, post, found);
    return found->send_why;
}

void posting_send_drop_approval(const posting_send_facts *facts, posting_book_post *post, uint8_t new_state) {
    posting_content_approval found;
    if (post->has_approval == 0) return;
    posting_send_judge(facts, post, &found);
    post->lost_why = pc_lost_why(facts, post, &found, new_state);
    post->earlier_why = post->lost_why;
    post->has_approval = 0;
    post->week_events = (posting_book_seats){{0}};
    post->approval_form = PC_FORM_OLD;
    memset(post->approved_hash, 0, POSTING_BOOK_HASH_BYTES);
    posting_send_keep_hash(facts, post);
}
