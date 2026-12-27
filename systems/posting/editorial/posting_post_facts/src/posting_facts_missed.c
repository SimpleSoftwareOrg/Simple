#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_post_facts/posting_post_facts.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

const posting_alert_record *posting_view_missed(const posting_view_facts *facts, const posts_entry *entry) {
    if (facts->alerts == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    return posting_alerts_missed_of(facts->alerts, entry->post_id);
}

const char *posting_view_no_step(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = posting_facts_own_pub(facts, entry);
    const uint8_t phase = posting_names_phase(facts, entry);
    const char *unsent = phase == POSTING_PHASE_OVER ? posting_facts_unsent_text(facts, entry) : NULL;
    if (unsent != NULL) return unsent;
    if (!posting_rows_closed(facts, entry, rec)) return NULL;
    unsent = post_known_unclear_words(&books, entry->post_id);
    return unsent != NULL ? unsent : missed_words_over(phase);
}
