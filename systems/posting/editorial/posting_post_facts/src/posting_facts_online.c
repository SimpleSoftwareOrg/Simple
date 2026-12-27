#include "systems/posting/editorial/posting_post_facts/posting_post_facts.h"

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

static bool is_new_text(const posts_entry *entry, const publications_record *online) {
    if (entry->state == EDITORIAL_POST_REJECTED_STATE || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    return online != NULL && entry->revision > online->revision;
}

const char *posting_facts_unsent_text(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (!is_new_text(entry, post_known_message_of_post(&books, entry->post_id))) return NULL;
    if (posting_facts_is_gone(facts, entry->post_id) || post_known_lost_change(&books, entry->post_id) != NULL) return NULL;
    return "the event is over, so this new text was not sent; the old text is still online. Nothing to do";
}

uint8_t posting_facts_withdrawn_for(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *online = post_known_message_of_post(&books, post_id);
    return online == NULL ? 0 : pub_follow_withdrawn_for(facts->follow, online->pub_id, online->channel);
}

int64_t posting_facts_wanted_since_us(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *online = posting_facts_is_online(facts, post_id) ? post_known_message_of_post(&books, post_id) : NULL;
    return online == NULL ? 0 : pub_follow_wanted_since_us(facts->follow, online->pub_id, online->channel);
}
