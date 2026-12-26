#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static uint8_t phase_of(const posting_view_facts *facts, const posts_entry *entry) {
    return entry == NULL ? POSTING_PHASE_AHEAD : posting_names_phase(facts, entry);
}

bool posting_rows_ahead(const posting_view_facts *facts, const posts_entry *entry) {
    return phase_of(facts, entry) == POSTING_PHASE_AHEAD;
}

static bool pub_never_left(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state == EDITORIAL_PUB_FAILED_STATE) return true;
    return rec->state == EDITORIAL_PUB_DUE_STATE &&
           posting_missed_is_late(rec->due_utc, facts->now_utc, facts->alerts->missed_limit_s);
}

static bool can_be_corrected(const posting_view_facts *facts, const posts_entry *entry) {
    return phase_of(facts, entry) == POSTING_PHASE_BEGUN && posting_facts_is_online(facts, entry->post_id);
}

bool posting_rows_closed(const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec) {
    uint8_t phase = phase_of(facts, entry);
    if (phase == POSTING_PHASE_AHEAD || can_be_corrected(facts, entry)) return false;
    if (rec != NULL) return phase == POSTING_PHASE_OVER && pub_never_left(facts, rec);
    if (posting_alerts_missed_of(facts->alerts, entry->post_id) != NULL) return phase == POSTING_PHASE_OVER;
    return entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE ||
           entry->state == EDITORIAL_POST_APPROVED_STATE;
}

bool posting_rows_too_late(const posting_view_facts *facts, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_STALE_STATE) return false;
    if (entry->wanted_revision != entry->revision || can_be_corrected(facts, entry)) return false;
    return phase_of(facts, entry) == POSTING_PHASE_BEGUN;
}

static bool ends_now(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    uint8_t phase = phase_of(facts, entry);
    if (record->kind == POSTING_ALERT_DRAFT_WAIT) return phase != POSTING_PHASE_AHEAD && !can_be_corrected(facts, entry);
    if (posting_facts_text_ends(facts, record, phase)) return true;
    return posting_alerts_ends_with_event(record->kind) && phase == POSTING_PHASE_OVER;
}

static const posting_book_sent *sent_of(const posting_view_facts *facts, const posting_alert_record *record) {
    uint32_t slot = facts->content == NULL ? POSTING_BOOK_PUBS : posting_book_find_pub(facts->content->pubs, record->subject);
    return slot < POSTING_BOOK_PUBS ? &facts->content->pubs[slot].sent : NULL;
}

int64_t posting_rows_start_online(const posting_view_facts *facts, const posting_alert_record *record) {
    const posting_book_sent *sent = sent_of(facts, record);
    return sent != NULL && (sent->known & POSTING_BOOK_SENT_START) != 0 ? sent->start_utc : record->due_utc;
}

static bool title_has_changed(const posting_view_facts *facts, const posting_alert_record *record, const posts_entry *entry) {
    const posting_book_sent *sent = sent_of(facts, record);
    const posting_content_event *event = posting_lines_event(facts->content, entry->event_id);
    uint8_t now[EDITORIAL_HASH_BYTES];
    if (sent == NULL || (sent->known & POSTING_BOOK_SENT_TITLE) == 0 || event == NULL || event->has_name == 0) return false;
    return sha256_of(event->name, event->name_len, now) && memcmp(now, sent->title_hash, sizeof now) != 0;
}

static bool source_of(const posting_view_facts *facts, const posts_entry *entry, uint8_t now[EDITORIAL_HASH_BYTES]) {
    const drafting_event *event = entry == NULL || facts->drafting == NULL ? NULL : drafting_event_find(facts->drafting, entry->event_id);
    draft_form_aim aim = {.content = facts->content};
    if (event == NULL || event->has_core == 0) return false;
    aim.channel = entry->channel;
    memcpy(aim.lang, entry->lang, sizeof aim.lang);
    return drafting_source_hash(event, aim, now);
}

static bool start_has_changed(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_content_event *event = entry == NULL ? NULL : posting_lines_event(facts->content, entry->event_id);
    const int64_t online_utc = posting_rows_start_online(facts, record);
    return event != NULL && event->has_core != 0 && online_utc > 0 && event->start_utc != online_utc;
}

static bool event_is_back(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    uint8_t now[EDITORIAL_HASH_BYTES];
    if (!source_of(facts, entry, now) || start_has_changed(facts, record) || title_has_changed(facts, record, entry)) return false;
    return posting_plans_online_from(&facts->alerts->plans, record->post_id, now);
}

static bool event_has_changed(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_plans *plans = &facts->alerts->plans;
    uint8_t now[EDITORIAL_HASH_BYTES];
    if (start_has_changed(facts, record) || (entry != NULL && title_has_changed(facts, record, entry))) return true;
    return source_of(facts, entry, now) && posting_plans_online_known(plans, record->post_id) && !posting_plans_online_from(plans, record->post_id, now);
}

static bool event_is_shown(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const drafting_event *event = entry == NULL || facts->drafting == NULL ? NULL : drafting_event_find(facts->drafting, entry->event_id);
    if (event == NULL || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    return event->has_core != 0 && event->core.status == POSTING_CONTENT_STATUS_PUBLISHED;
}

bool posting_rows_is_no_news(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_PUB_ATTENTION) return false;
    if (record->reason == POSTING_ALERT_REASON_EVENT_HIDDEN) return event_is_shown(facts, record);
    return record->reason == POSTING_ALERT_REASON_EVENT && event_is_back(facts, record);
}

bool posting_rows_is_event_news(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->active == 0 || record->kind != POSTING_ALERT_PUB_ATTENTION) return false;
    if (record->reason == POSTING_ALERT_REASON_EVENT || record->reason == POSTING_ALERT_REASON_ADDRESS) return !posting_rows_is_no_news(facts, record);
    return posting_facts_text_is_dropped(facts, record) && event_has_changed(facts, record);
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
    if (record->kind != POSTING_ALERT_APPROVAL_LOST) return false;
    return posting_facts_is_being_sent(facts, posts_find(facts->posts, record->post_id)) || told_as_left_online(facts, record);
}

bool posting_rows_alert_shown(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->active == 0) return false;
    if (posting_alerts_not_sent(record)) return posting_alerts_leads_line(facts->alerts, record, facts->now_utc);
    if (posting_facts_tells_withdrawal(facts, record)) return true;
    if (posting_facts_has_to_go(facts, record)) return true;
    if (posting_facts_text_is_dropped(facts, record) && !event_has_changed(facts, record)) return false;
    if (posting_rows_is_no_news(facts, record) || lost_approval_is_told_elsewhere(facts, record)) return false;
    return !posting_facts_text_is_moot(facts, record) && !ends_now(facts, record);
}

const char *posting_rows_no_step(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (!posting_alerts_ends_with_event(record->kind)) return NULL;
    if (record->kind == POSTING_ALERT_DRAFT_WAIT && can_be_corrected(facts, entry)) return NULL;
    if (record->kind == POSTING_ALERT_APPROVAL_LOST && posting_facts_unclear_words(facts, record->post_id) != NULL) return NULL;
    return missed_words_over(phase_of(facts, entry));
}

bool posting_rows_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    missed_words_old old = {.channel = record->channel};
    if (!posting_alerts_not_sent(record)) return false;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *other = &facts->alerts->records[slot];
        if (!posting_alerts_in_line(other, record->channel, facts->now_utc)) continue;
        old.count += 1u;
        if (posting_rows_ahead(facts, posts_find(facts->posts, other->post_id))) old.ahead += 1u;
    }
    missed_words_not_sent(buf, &old);
    return true;
}

const uint8_t *posting_view_event_of(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    return entry == NULL ? NULL : entry->event_id;
}
