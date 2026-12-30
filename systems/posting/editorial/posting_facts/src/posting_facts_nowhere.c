#include "lib/base/core/str.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

static bool has_failed(const publications_record *rec) {
    return rec != NULL && rec->state == EDITORIAL_PUB_FAILED_STATE;
}

bool posting_facts_goes_nowhere(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    if (post_known_missed_of(&books, entry) != NULL || posting_rows_closed(facts, entry, NULL) || has_failed(post_known_own_pub(&books, entry))) return false;
    return posting_content_goes_nowhere(facts->content, entry->post_id);
}

bool posting_facts_lost_its_place(const posting_view_facts *facts, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_STALE_STATE || posting_rows_closed(facts, entry, NULL) || posting_rows_too_late(facts, entry)) return false;
    return core_str_same(posting_facts_next(facts, entry).action, "route_ids_set");
}

void posting_facts_put_nowhere_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    week_batch_counts week;
    posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    post_known_put_nowhere_why(&books, buf, entry, posting_view_facts_post_held(facts, entry, &week));
    posting_view_buf_mark_step(buf, "route_ids_set");
    if (entry->state == EDITORIAL_POST_SCHEDULED_STATE) posting_facts_stands(buf, facts, entry, STANDS_NOW_WHERE);
    posting_facts_put_name_tail(buf, facts, entry);
}

bool posting_facts_put_nowhere_change(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *old = publications_by_id(facts->pubs, record->subject);
    const posts_entry *entry = old == NULL ? NULL : posts_find(facts->posts, old->post_id);
    uint16_t route_id = 0;
    live_words_case item;
    if (entry == NULL) return false;
    item = posting_facts_live_case(facts, record);
    if (!post_known_moved_away(entry, &item)) return false;
    if (!posting_content_change_has_no_place(facts->content, entry->post_id, &route_id)) return false;
    approval_words_nowhere_change(buf, entry->channel, route_id);
    posting_view_buf_mark_step(buf, "route_ids_set");
    (void)posting_names_append_time(buf, facts, old->live_utc, " at ");
    posting_view_buf_cstr(buf, "; then call edit and approve, and Simple changes the old post");
    return true;
}
