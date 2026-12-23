#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static uint8_t phase_of(const posting_view_facts *facts, const posts_entry *entry) {
    return entry == NULL ? POSTING_PHASE_AHEAD : posting_names_phase(facts, entry);
}

bool posting_rows_over(const posting_view_facts *facts, const posts_entry *entry) {
    return phase_of(facts, entry) == POSTING_PHASE_OVER;
}

static bool pub_never_left(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state == EDITORIAL_PUB_FAILED_STATE) return true;
    return rec->state == EDITORIAL_PUB_DUE_STATE &&
           posting_missed_is_late(rec->due_utc, facts->now_utc, facts->alerts->missed_limit_s);
}

static bool post_never_left(const posting_view_facts *facts, const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE ||
           entry->state == EDITORIAL_POST_APPROVED_STATE ||
           posting_alerts_missed_of(facts->alerts, entry->post_id) != NULL;
}

bool posting_rows_closed(const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec) {
    if (entry == NULL || !posting_rows_over(facts, entry)) return false;
    return rec != NULL ? pub_never_left(facts, rec) : post_never_left(facts, entry);
}

bool posting_rows_alert_over(const posting_view_facts *facts, const posting_alert_record *record) {
    return posting_alerts_ends_with_event(record->kind) && posting_rows_over(facts, posts_find(facts->posts, record->post_id));
}

bool posting_rows_alert_shown(const posting_view_facts *facts, const posting_alert_record *record) {
    if (record->active == 0) return false;
    if (posting_alerts_not_sent(record)) return posting_alerts_leads_line(facts->alerts, record, facts->now_utc);
    return !posting_rows_alert_over(facts, record);
}

const char *posting_rows_no_step(const posting_view_facts *facts, const posting_alert_record *record) {
    if (!posting_alerts_ends_with_event(record->kind) || record->kind == POSTING_ALERT_DRAFT_WAIT) return NULL;
    return missed_words_over(phase_of(facts, posts_find(facts->posts, record->post_id)));
}

bool posting_rows_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    missed_words_old old = {.channel = record->channel};
    if (!posting_alerts_not_sent(record)) return false;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *other = &facts->alerts->records[slot];
        if (!posting_alerts_in_line(other, record->channel, facts->now_utc)) continue;
        old.count += 1u;
        if (phase_of(facts, posts_find(facts->posts, other->post_id)) == POSTING_PHASE_AHEAD) old.ahead += 1u;
    }
    missed_words_not_sent(buf, &old);
    return true;
}
