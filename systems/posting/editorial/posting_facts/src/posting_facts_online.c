#include "systems/posting/editorial/posting_facts/posting_facts.h"

bool posting_facts_is_gone(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *online = post_known_message_of_post(&books, post_id);
    if (online == NULL || facts->marks == NULL || !pub_marks_gone_utc(facts->marks, online->pub_id, online->channel, NULL)) return false;
    return post_known_typed_number(&books, online->pub_id).len == 0u;
}

bool posting_facts_is_online(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_message_of_post(&books, post_id) != NULL && !posting_facts_is_gone(facts, post_id);
}

const char *posting_facts_unsent_text(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (!post_known_is_new_text(entry, post_known_message_of_post(&books, entry->post_id))) return NULL;
    if (posting_facts_is_gone(facts, entry->post_id) || post_known_lost_change(&books, entry->post_id) != NULL) return NULL;
    return "the event is over, so this new text was not sent; the old text is still online. Nothing to do";
}

int64_t posting_facts_wanted_since_us(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *online = posting_facts_is_online(facts, post_id) ? post_known_message_of_post(&books, post_id) : NULL;
    return online == NULL ? 0 : pub_follow_wanted_since_us(facts->follow, online->pub_id, online->channel);
}
