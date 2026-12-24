#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static const publications_record *message_of_post(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_book_pub *online = facts->content == NULL ? NULL : posting_book_online(facts->content->pubs, post_id);
    return online == NULL || facts->pubs == NULL ? NULL : publications_by_id(facts->pubs, online->pub_id);
}

bool posting_facts_event_is_hidden(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    return posting_content_approval_of(facts->content, post_id, &found) && found.event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC;
}

bool posting_facts_is_gone(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const publications_record *online = message_of_post(facts, post_id);
    if (online == NULL || facts->marks == NULL || !pub_marks_gone_utc(facts->marks, online->pub_id, online->channel, NULL)) return false;
    return posting_facts_typed_number(facts, online->pub_id).len == 0u;
}

bool posting_facts_is_online(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return message_of_post(facts, post_id) != NULL && !posting_facts_is_gone(facts, post_id);
}

static bool is_new_text(const posts_entry *entry, const publications_record *online) {
    if (entry->state == EDITORIAL_POST_REJECTED_STATE || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    return online != NULL && entry->revision > online->revision;
}

const char *posting_facts_unsent_text(const posting_view_facts *facts, const posts_entry *entry) {
    if (!is_new_text(entry, message_of_post(facts, entry->post_id))) return NULL;
    if (posting_facts_is_gone(facts, entry->post_id) || posting_facts_lost_change(facts, entry->post_id) != NULL) return NULL;
    return "the event is over, so this new text was not sent; the old text is still online. Nothing to do";
}

static bool is_about_text(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_POST_GONE) return true;
    if (record->kind == POSTING_ALERT_PUB_ATTENTION) {
        if (posting_facts_is_double(facts, record)) return false;
        if (posting_facts_left_online(facts, record)) return true;
        if (posting_facts_text_is_dropped(facts, record)) return !posting_facts_event_is_hidden(facts, record->post_id);
        return record->reason == POSTING_ALERT_REASON_EVENT || record->reason == POSTING_ALERT_REASON_ADDRESS ||
               record->reason == POSTING_ALERT_REASON_CHANGE_REFUSED;
    }
    return record->kind == POSTING_ALERT_PUB_WAIT && posting_facts_lost_change(facts, record->post_id) != NULL;
}

bool posting_facts_text_ends(const posting_view_facts *facts, const posting_alert_record *record, uint8_t phase) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (phase != POSTING_PHASE_OVER || message_of_post(facts, record->post_id) == NULL || !is_about_text(facts, record)) return false;
    return entry != NULL && entry->state != EDITORIAL_POST_WITHDRAWN_STATE;
}

static bool lost_is_moot(const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *pub = publications_by_id(facts->pubs, record->subject);
    if (record->kind != POSTING_ALERT_PUB_WAIT && record->kind != POSTING_ALERT_UNKNOWN_GAVE_UP) return false;
    return pub != NULL && pub_follow_lost_is_moot(facts->follow, pub);
}

bool posting_facts_tells_withdrawal(const posting_view_facts *facts, const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_PUB_ATTENTION && pub_follow_withdrawal_stands(facts->follow, record->subject, record->channel);
}

uint8_t posting_facts_withdrawn_for(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const publications_record *online = message_of_post(facts, post_id);
    return online == NULL ? 0 : pub_follow_withdrawn_for(facts->follow, online->pub_id, online->channel);
}

int64_t posting_facts_wanted_since_us(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const publications_record *online = posting_facts_is_online(facts, post_id) ? message_of_post(facts, post_id) : NULL;
    return online == NULL ? 0 : pub_follow_wanted_since_us(facts->follow, online->pub_id, online->channel);
}

static bool tells_a_withdrawal(uint8_t reason) {
    return (reason > EDITORIAL_FOLLOW_ALERT_CHANGED && reason < POSTING_ALERT_REASON_DELETE_REFUSED) ||
           reason == POSTING_ALERT_REASON_PLACE_MOVED || reason == POSTING_ALERT_REASON_CANNOT_DELETE;
}

static bool a_newer_text_is_told(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    if (!posting_content_approval_of(facts->content, entry->post_id, &found)) return false;
    return found.edits_live != 0 || posting_facts_alerts_held_back(facts, entry);
}

static bool has_a_newer_text(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || record->reason != EDITORIAL_FOLLOW_ALERT_CHANGED || entry == NULL) return false;
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE) return false;
    if (posting_facts_tells_withdrawal(facts, record) || posting_facts_left_online(facts, record)) return false;
    return posting_facts_typed_number(facts, record->subject).len == 0u && a_newer_text_is_told(facts, entry);
}

static bool is_wanted_again(const posting_view_facts *facts, const posting_alert_record *record) {
    const pub_follow_action *action = pub_follow_action_for(facts->follow, record->subject, record->channel);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || !tells_a_withdrawal(record->reason)) return false;
    return action != NULL && action->wanted_again != 0;
}

bool posting_facts_text_is_moot(const posting_view_facts *facts, const posting_alert_record *record) {
    const bool is_change = record->kind == POSTING_ALERT_PUB_ATTENTION && record->reason == POSTING_ALERT_REASON_EVENT;
    if (lost_is_moot(facts, record)) return true;
    if (is_wanted_again(facts, record) || has_a_newer_text(facts, record)) return true;
    if (!is_change && record->kind != POSTING_ALERT_DRAFT_WAIT) return false;
    return posting_facts_is_gone(facts, record->post_id);
}

bool posting_facts_holds_a_new_post(const posting_view_facts *facts, const posts_entry *entry) {
    posting_content_approval found;
    if (!posting_content_approval_of(facts->content, entry->post_id, &found)) return false;
    return found.older_live >= POSTING_CONTENT_LIVE_KEPT && found.edits_live == 0;
}
