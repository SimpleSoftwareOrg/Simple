#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

enum { MATCH_TEXT_MAX = 80 };

static bool is_new_held(const posting_view_facts *facts, const posting_alert_record *record) {
    return posting_facts_left_online(facts, record) && !posting_facts_is_double(facts, record);
}

static const publications_record *match_of(const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *pub;
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || facts->pubs == NULL) return NULL;
    pub = publications_by_id(facts->pubs, record->subject);
    if (pub == NULL || pub->is_number_found == 0 || pub->state != EDITORIAL_PUB_LIVE_STATE) return NULL;
    return posting_facts_is_double(facts, record) ? NULL : pub;
}

bool posting_facts_is_match(const posting_view_facts *facts, const posting_alert_record *record) {
    return match_of(facts, record) != NULL;
}

static live_words_match text_words(const posting_view_facts *facts, const publications_record *pub) {
    const posts_entry *entry = posts_find(facts->posts, pub->post_id);
    live_words_match item = {.number = message_number_shown(publications_remote_id(facts->pubs, pub))};
    if (entry == NULL) return item;
    item.is_withdrawn = entry->state == EDITORIAL_POST_WITHDRAWN_STATE ? 1u : 0u;
    if (entry->revision != pub->revision) return item;
    const core_str_t text = posts_text_of(facts->posts, entry->post_id);
    if (text.ptr == NULL) return item;
    item.text = (core_str_t){text.ptr, posting_utf8_prefix(text.ptr, text.len, MATCH_TEXT_MAX)};
    item.is_cut = item.text.len < text.len ? 1u : 0u;
    return item;
}

static bool new_text_waits(const posts_entry *entry, const publications_record *pub) {
    if (entry->revision == pub->revision) return false;
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static live_words_match words_of(const posting_view_facts *facts, const posting_alert_record *record, const publications_record *pub) {
    live_words_match item = text_words(facts, pub);
    const posts_entry *entry = posts_find(facts->posts, pub->post_id);
    const bool is_waiting = entry != NULL && new_text_waits(entry, pub);
    item.is_new_held = is_waiting || is_new_held(facts, record) ? 1u : 0u;
    if (entry == NULL || is_waiting) return item;
    item.is_changed = entry->revision != pub->revision || entry->state == EDITORIAL_POST_STALE_STATE ? 1u : 0u;
    return item;
}

bool posting_facts_put_match(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *pub = match_of(facts, record);
    if (pub == NULL) return false;
    const live_words_match item = words_of(facts, record, pub);
    live_words_found(buf, &item);
    (void)posting_names_append_time(buf, facts, pub->live_utc, " found=");
    return true;
}

bool posting_facts_put_match_action(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *pub = match_of(facts, record);
    if (pub == NULL) return false;
    const live_words_match item = words_of(facts, record, pub);
    posting_view_buf_id(buf, " action=resolve pub_id=", pub->pub_id);
    posting_view_buf_cstr(buf, " do=");
    live_words_found_do(buf, &item);
    return true;
}
