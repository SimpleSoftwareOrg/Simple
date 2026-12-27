#include <string.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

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

static bool ends_now(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    uint8_t phase = post_known_phase_of(&books, entry, facts->now_utc);
    if (record->kind == POSTING_ALERT_DRAFT_WAIT) return phase != POSTING_PHASE_AHEAD && !posting_rows_can_be_corrected(facts, entry);
    if (posting_facts_text_ends(facts, record, phase)) return true;
    return posting_alerts_ends_with_event(record->kind) && phase == POSTING_PHASE_OVER;
}

bool posting_rows_is_event_news(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (record->active == 0 || record->kind != POSTING_ALERT_PUB_ATTENTION) return false;
    if (record->reason == POSTING_ALERT_REASON_EVENT || record->reason == POSTING_ALERT_REASON_ADDRESS) return !post_known_is_no_news(&books, record);
    return posting_facts_text_is_dropped(facts, record) && post_known_event_has_changed(&books, record);
}

static bool told_as_left_online(const posting_view_facts *facts, const posting_alert_record *lost) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *other = &facts->alerts->records[slot];
        if (other->active == 0 || memcmp(other->post_id, lost->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (posting_facts_left_online(facts, other)) return true;
    }
    return false;
}

static bool lost_approval_is_told_elsewhere(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (record->kind != POSTING_ALERT_APPROVAL_LOST) return false;
    return post_known_is_being_sent(&books, posts_find(facts->posts, record->post_id)) || told_as_left_online(facts, record);
}

static bool deletion_is_asked_again(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION) return false;
    const publications_record *rec = facts->pubs == NULL ? NULL : publications_by_id(facts->pubs, record->subject);
    if (post_known_held_deletion(&books, rec, facts->now_utc) == CHANGE_HELD_NOT) return false;
    return pub_follow_deletion_hold(facts->pubs, facts->content, rec) == PUB_FOLLOW_HOLD_NONE;
}

static bool alert_is_a_deletion(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_tells_withdrawal(&books, record) || posting_facts_has_to_go(facts, record);
}

bool posting_rows_alert_shown(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    if (record->active == 0) return false;
    if (posting_alerts_not_sent(record)) return posting_alerts_leads_line(facts->alerts, record, facts->now_utc);
    if (deletion_is_asked_again(facts, record)) return false;
    if (alert_is_a_deletion(facts, record)) return true;
    if (posting_facts_text_is_dropped(facts, record) && !post_known_event_has_changed(&books, record)) return false;
    if (post_known_is_no_news(&books, record) || lost_approval_is_told_elsewhere(facts, record)) return false;
    return !posting_facts_text_is_moot(facts, record) && !ends_now(facts, record);
}
