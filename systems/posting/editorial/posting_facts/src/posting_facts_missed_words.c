#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"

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
