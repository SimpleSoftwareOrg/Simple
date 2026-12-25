#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

const posting_alert_record *posting_view_missed(const posting_view_facts *facts, const posts_entry *entry) {
    if (facts->alerts == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    return posting_alerts_missed_of(facts->alerts, entry->post_id);
}

void posting_facts_put_why_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed) {
    const bool is_missed = missed->kind == POSTING_ALERT_POST_MISSED;
    if (is_missed && posting_content_goes_nowhere(facts->content, missed->post_id)) posting_view_buf_cstr(buf, "it has no destination; ");
    if (is_missed) posting_facts_put_held_reason(buf, facts, posts_find(facts->posts, missed->post_id));
    if (is_missed && posting_facts_day_turned_quiet(facts, missed->post_id)) posting_view_buf_cstr(buf, "its day is a quiet day; ");
    posting_alerts_put_reason(buf, missed);
}

void posting_view_append_missed(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *missed) {
    posting_view_buf_cstr(buf, "missed");
    (void)posting_names_append_time(buf, facts, missed->due_utc, ", planned for ");
    posting_view_buf_cstr(buf, ", not sent: ");
    posting_facts_put_why_missed(buf, facts, missed);
}

const char *posting_view_no_step(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec = posting_view_facts_pub_id(entry, pub_id) ? publications_by_id(facts->pubs, pub_id) : NULL;
    const uint8_t phase = posting_names_phase(facts, entry);
    const char *unsent = phase == POSTING_PHASE_OVER ? posting_facts_unsent_text(facts, entry) : NULL;
    if (unsent != NULL) return unsent;
    if (!posting_rows_closed(facts, entry, rec)) return NULL;
    unsent = posting_facts_unclear_words(facts, entry->post_id);
    return unsent != NULL ? unsent : missed_words_over(phase);
}

void posting_view_put_no_step(posting_view_buf *buf, const char *label, const char *note, const char *end) {
    if (note == NULL) return;
    posting_view_buf_cstr(buf, label);
    posting_view_buf_cstr(buf, note);
    posting_view_buf_cstr(buf, end);
}
