#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_post_facts/posting_post_facts.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

uint8_t posting_rows_phase_of(const posting_view_facts *facts, const posts_entry *entry) {
    return entry == NULL ? POSTING_PHASE_AHEAD : posting_names_phase(facts, entry);
}

bool posting_rows_ahead(const posting_view_facts *facts, const posts_entry *entry) {
    return posting_rows_phase_of(facts, entry) == POSTING_PHASE_AHEAD;
}

static bool pub_never_left(const posting_view_facts *facts, const publications_record *rec) {
    if (rec->state == EDITORIAL_PUB_FAILED_STATE) return true;
    return rec->state == EDITORIAL_PUB_DUE_STATE &&
           posting_missed_is_late(rec->due_utc, facts->now_utc, facts->alerts->missed_limit_s);
}

bool posting_rows_can_be_corrected(const posting_view_facts *facts, const posts_entry *entry) {
    return posting_rows_phase_of(facts, entry) == POSTING_PHASE_BEGUN && posting_facts_is_online(facts, entry->post_id);
}

bool posting_rows_closed(const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec) {
    uint8_t phase = posting_rows_phase_of(facts, entry);
    if (phase == POSTING_PHASE_AHEAD || posting_rows_can_be_corrected(facts, entry)) return false;
    if (rec != NULL) return phase == POSTING_PHASE_OVER && pub_never_left(facts, rec);
    return posting_answer_lines_state_closed(entry->state, posting_alerts_missed_of(facts->alerts, entry->post_id) != NULL, phase);
}

bool posting_rows_too_late(const posting_view_facts *facts, const posts_entry *entry) {
    return posting_answer_lines_state_too_late(entry, posting_rows_can_be_corrected(facts, entry), posting_rows_phase_of(facts, entry));
}

const char *posting_rows_no_step(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (!posting_alerts_ends_with_event(record->kind)) return NULL;
    if (record->kind == POSTING_ALERT_DRAFT_WAIT && posting_rows_can_be_corrected(facts, entry)) return NULL;
    if (record->kind == POSTING_ALERT_APPROVAL_LOST && post_known_unclear_words(&books, record->post_id) != NULL) return NULL;
    return missed_words_over(posting_rows_phase_of(facts, entry));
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
