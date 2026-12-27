#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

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

static bool is_about_text(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (record->kind == POSTING_ALERT_POST_GONE) return true;
    if (record->kind == POSTING_ALERT_PUB_ATTENTION) {
        if (post_known_is_double(&books, record)) return false;
        if (posting_facts_left_online(facts, record)) return true;
        if (posting_facts_text_is_dropped(facts, record)) return !post_known_event_is_hidden(&books, record->post_id);
        return record->reason == POSTING_ALERT_REASON_EVENT || record->reason == POSTING_ALERT_REASON_ADDRESS ||
               record->reason == POSTING_ALERT_REASON_CHANGE_REFUSED;
    }
    return record->kind == POSTING_ALERT_PUB_WAIT && post_known_lost_change(&books, record->post_id) != NULL;
}

bool posting_facts_text_ends(const posting_view_facts *facts, const posting_alert_record *record, uint8_t phase) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (phase != POSTING_PHASE_OVER || post_known_message_of_post(&books, record->post_id) == NULL || !is_about_text(facts, record)) return false;
    return entry != NULL && entry->state != EDITORIAL_POST_WITHDRAWN_STATE;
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

static bool a_newer_text_is_told(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    if (!posting_content_approval_of(facts->content, entry->post_id, &found)) return false;
    return found.edits_live != 0 || posting_facts_alerts_held_back(facts, entry);
}

static bool has_a_newer_text(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || record->reason != EDITORIAL_FOLLOW_ALERT_CHANGED || entry == NULL) return false;
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE) return false;
    if (post_known_tells_withdrawal(&books, record) || posting_facts_left_online(facts, record)) return false;
    return post_known_typed_number(&books, record->subject).len == 0u && a_newer_text_is_told(facts, entry);
}

bool posting_facts_text_is_moot(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const bool is_change = record->kind == POSTING_ALERT_PUB_ATTENTION && record->reason == POSTING_ALERT_REASON_EVENT;
    if (post_known_lost_is_moot(&books, record)) return true;
    if (post_known_is_wanted_again(&books, record) || has_a_newer_text(facts, record)) return true;
    if (!is_change && record->kind != POSTING_ALERT_DRAFT_WAIT) return false;
    return posting_facts_is_gone(facts, record->post_id);
}
