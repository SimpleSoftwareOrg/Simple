#include <string.h>

#include "systems/posting/shared/posting_send_check/src/posting_send_steps.h"

const posting_route_ids *posting_send_ids_for(const posting_send_facts *facts, const posting_book_post *post) {
    posting_route_subject subject = posting_event_book_subject(facts->events, post);
    return posting_route_ids_for(facts->places, &subject);
}

uint8_t posting_send_is_test(const posting_send_facts *facts, uint8_t channel) {
    return posting_route_account_of(facts->places, channel) == POSTING_ROUTE_ACCOUNT_TEST ? 1u : 0u;
}

bool posting_send_stands_here(const posting_send_facts *facts, const posting_book_post *post, const posting_book_pub *pub) {
    posting_route_subject subject = posting_event_book_subject(facts->events, post);
    const posting_route_ids *sent = posting_book_sent_place(pub);
    posting_route_applied now;
    if (sent == NULL || sent->is_test != posting_send_is_test(facts, pub->channel)) return false;
    if (memcmp(post->post_id, pub->post_id, POSTING_BOOK_ID_BYTES) != 0) return false;
    if (!posting_route_apply(facts->places, &subject, &now) || (subject.needs_route != 0 && now.has_route == 0)) return false;
    return posting_route_same_place(sent, posting_route_ids_for(facts->places, &subject));
}

void posting_send_judge_route(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest) {
    dest->subject = posting_event_book_subject(facts->events, post);
    dest->approved_story = post->setup.route.is_story;
    dest->place_changed_us = post->setup.place_changed_us;
    dest->marks = posting_route_marks(&post->setup, &facts->counts, posting_book_pictures_kind(post));
    if (!posting_route_apply(facts->places, &dest->subject, &dest->route)) dest->route_why = POSTING_APPROVAL_NO_ROUTE;
    if (dest->route.other_brands != 0) dest->route_why = POSTING_APPROVAL_OTHER_BRANDS;
    if (dest->subject.needs_route != 0 && dest->route.has_route == 0) dest->route_why = POSTING_APPROVAL_NO_ROUTE;
    dest->place_moved = memcmp(post->setup.route.place, dest->route.place, POSTING_ROUTE_PLACE_BYTES) != 0 ? 1u : 0u;
    if ((dest->marks & POSTING_ROUTE_PLACE_CHANGED) != 0) dest->place_moved = 1;
}

bool posting_send_has_moved(const posting_send_facts *facts, const posting_book_post *post) {
    posting_content_approval found;
    memset(&found, 0, sizeof found);
    posting_send_judge_route(facts, post, &found);
    return found.place_moved != 0;
}

void posting_send_note_changes(const posting_send_facts *facts, posting_book_post *posts, int64_t time_us) {
    for (uint32_t index = 0; index < POSTING_BOOK_POSTS; index++) {
        posting_book_post *post = &posts[index];
        posting_route_subject subject;
        posting_route_applied now;
        if (!posting_book_waits_to_go(post) || !posting_event_book_has_event_of(facts->events, post)) continue;
        subject = posting_event_book_subject(facts->events, post);
        if (posting_route_apply(facts->places, &subject, &now)) posting_route_note(&post->setup, &now, time_us);
    }
}

bool posting_send_form_of(const posting_send_facts *facts, const posting_book_post *post, posting_route_form *dest) {
    posting_route_subject subject = posting_event_book_subject(facts->events, post);
    return posting_route_form_for(facts->places, &subject, NULL, dest);
}
