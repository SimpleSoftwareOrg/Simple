#include <stddef.h>

#include "systems/posting/shared/posting_send_check/src/posting_send_steps.h"

static const posting_route_ids *pc_place_of(const posting_send_facts *facts, const posting_book_pub *pub,
                                            const posting_book_post *post) {
    const posting_book_pub *message = pub->due_utc == 0 ? posting_book_message_of(facts->pubs, pub) : NULL;
    if (pub->due_utc != 0) return post == NULL ? NULL : posting_send_ids_for(facts, post);
    return posting_book_sent_place(message);
}

static uint8_t pc_bot_of(const posting_send_facts *facts, const posting_book_pub *pub, const posting_route_ids *place) {
    if (place == NULL) return 0u;
    return pub->due_utc != 0 ? posting_send_is_test(facts, pub->channel) : place->is_test;
}

void posting_send_note_sent(const posting_send_facts *facts, posting_book_pub *pub, bool again) {
    uint32_t slot = again ? PC_NO_SLOT : posting_book_find_revision(facts->posts, pub->post_id, pub->revision);
    const posting_book_post *post = slot == PC_NO_SLOT ? NULL : &facts->posts[slot];
    const posting_event_book_event *event = post == NULL ? NULL : posting_send_event_of(facts, post);
    posting_book_words words = {.post = post, .place = pc_place_of(facts, pub, post)};
    words.is_test = pc_bot_of(facts, pub, words.place);
    words.has_start = post != NULL && !posting_approval_has_no_event(post->event_id) ? 1u : 0u;
    if (event != NULL && event->has_name != 0 && event->name_len <= POSTING_EVENT_BOOK_NAME_MAX) {
        words.has_title = 1;
        words.title = event->name;
        words.title_bytes = event->name_len;
    }
    posting_book_fill_sent(&pub->sent, &words);
}
