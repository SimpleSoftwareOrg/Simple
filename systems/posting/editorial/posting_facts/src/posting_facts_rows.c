#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

bool posting_rows_can_be_corrected(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_phase_of(&books, entry, facts->now_utc) == POSTING_PHASE_BEGUN && posting_facts_is_online(facts, entry->post_id);
}

bool posting_rows_closed(const posting_view_facts *facts, const posts_entry *entry, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    uint8_t phase = post_known_phase_of(&books, entry, facts->now_utc);
    if (phase == POSTING_PHASE_AHEAD || posting_rows_can_be_corrected(facts, entry)) return false;
    if (rec != NULL) return phase == POSTING_PHASE_OVER && post_known_pub_never_left(&books, rec, facts->now_utc);
    return posting_answer_lines_state_closed(entry->state, posting_alerts_missed_of(facts->alerts, entry->post_id) != NULL, phase);
}

bool posting_rows_too_late(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    return posting_answer_lines_state_too_late(entry, posting_rows_can_be_corrected(facts, entry), post_known_phase_of(&books, entry, facts->now_utc));
}

const char *posting_rows_no_step(const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    if (!posting_alerts_ends_with_event(record->kind)) return NULL;
    if (record->kind == POSTING_ALERT_DRAFT_WAIT && posting_rows_can_be_corrected(facts, entry)) return NULL;
    if (record->kind == POSTING_ALERT_APPROVAL_LOST && post_known_unclear_words(&books, record->post_id) != NULL) return NULL;
    return missed_words_over(post_known_phase_of(&books, entry, facts->now_utc));
}

const char *posting_view_no_step(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = post_known_own_pub(&books, entry);
    const uint8_t phase = post_known_phase(&books, entry, facts->now_utc);
    const char *unsent = phase == POSTING_PHASE_OVER ? posting_facts_unsent_text(facts, entry) : NULL;
    if (unsent != NULL) return unsent;
    if (!posting_rows_closed(facts, entry, rec)) return NULL;
    unsent = post_known_unclear_words(&books, entry->post_id);
    return unsent != NULL ? unsent : post_known_over_words(&books, entry->post_id, phase);
}

bool posting_rows_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_put_not_sent(&books, buf, record, facts->now_utc);
}
