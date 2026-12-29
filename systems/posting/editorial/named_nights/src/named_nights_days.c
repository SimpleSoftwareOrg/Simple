#include "systems/posting/editorial/named_nights/named_nights.h"
#include "systems/posting/editorial/unnamed_days/unnamed_days.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

named_nights_ask named_nights_ask_of(const posting_content_state *content, const week_watch_state *week, const posts_entry *entry, int64_t now_utc) {
    return (named_nights_ask){.content = content, .week = week, .post_id = entry->post_id, .event_id = entry->event_id, .now_utc = now_utc,
                              .start_utc = entry->event_start_utc};
}

bool named_nights_put_days(posting_view_buf *words, const named_nights_ask *ask, const named_nights *given, core_str_t text) {
    const post_nights_row *row = post_nights_find(&ask->week->names, ask->post_id);
    unnamed_days_ask days = {.week = ask->week, .text = text, .start_utc = ask->start_utc, .now_utc = ask->now_utc, .lead = ""};
    if (!posting_approval_has_no_event(ask->event_id)) return false;
    if (given->is_given != 0) {
        days.event_ids = given->fact.event_ids;
        days.count = given->fact.count;
    } else if (row != NULL) {
        days.event_ids = row->event_ids[0];
        days.count = row->count;
    }
    if (!unnamed_days_put(words, &days)) return false;
    posting_view_buf_raw(words, "\n", 1u);
    return true;
}
