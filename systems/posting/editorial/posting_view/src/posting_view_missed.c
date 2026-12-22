#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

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

void posting_view_put_post_state(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    bool missed = posting_view_missed(facts, entry) != NULL;
    posting_view_buf_cstr(buf, missed ? "missed" : posting_view_post_state_name(entry->state));
}
