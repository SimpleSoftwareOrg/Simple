#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

const posting_alert_record *posting_view_missed(const posting_view_facts *facts, const posts_entry *entry) {
    if (facts->alerts == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    return posting_alerts_missed_of(facts->alerts, entry->post_id);
}

void posting_view_append_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed) {
    posting_view_buf_cstr(buf, "missed");
    (void)posting_names_append_time(buf, facts, missed->due_utc, ", planned for ");
    posting_view_buf_cstr(buf, ", not sent: ");
    posting_alerts_put_reason(buf, missed);
}

const char *posting_view_no_step(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec = posting_view_facts_pub_id(entry, pub_id) ? publications_by_id(facts->pubs, pub_id) : NULL;
    const posting_alert_record *missed = posting_view_missed(facts, entry);
    if (posting_rows_closed(facts, entry, rec)) return missed_words_over(POSTING_PHASE_OVER);
    return missed != NULL ? posting_rows_no_step(facts, missed) : NULL;
}

void posting_view_put_no_step(posting_view_buf *buf, const char *label, const char *note, const char *end) {
    if (note == NULL) return;
    posting_view_buf_cstr(buf, label);
    posting_view_buf_cstr(buf, note);
    posting_view_buf_cstr(buf, end);
}
