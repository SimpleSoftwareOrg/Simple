#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/week_words/week_words.h"

void posting_facts_put_week_left_out(posting_view_buf *buf, const posting_view_facts *facts) {
    week_words_put_left_out(buf, facts->alerts == NULL ? NULL : &facts->alerts->week);
}

bool posting_facts_put_week(posting_view_buf *buf, const posting_view_facts *facts, const uint8_t *post_id,
                            const char *lead) {
    const week_words_ask ask = {.post_id = post_id, .now_utc = facts->now_utc, .lead = lead};
    return facts->alerts != NULL && week_words_put(buf, &facts->alerts->week, &ask);
}

void posting_view_put_week(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_facts_put_week(buf, facts, entry->post_id, "week: ")) posting_view_buf_raw(buf, "\n", 1u);
}
