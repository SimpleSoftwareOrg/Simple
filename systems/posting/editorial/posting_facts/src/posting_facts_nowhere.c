#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

const publications_record *posting_facts_own_pub(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    return posting_view_facts_pub_id(entry, pub_id) ? publications_by_id(facts->pubs, pub_id) : NULL;
}

static bool has_failed(const publications_record *rec) {
    return rec != NULL && rec->state == EDITORIAL_PUB_FAILED_STATE;
}

bool posting_facts_goes_nowhere(const posting_view_facts *facts, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    if (posting_view_missed(facts, entry) != NULL || posting_rows_closed(facts, entry, NULL) || has_failed(posting_facts_own_pub(facts, entry))) return false;
    return posting_content_goes_nowhere(facts->content, entry->post_id);
}

bool posting_facts_lost_its_place(const posting_view_facts *facts, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_STALE_STATE || posting_rows_closed(facts, entry, NULL) || posting_rows_too_late(facts, entry)) return false;
    return strcmp(posting_facts_next(facts, entry).action, "route_ids_set") == 0;
}

bool posting_facts_alerts_nowhere(const posting_view_facts *facts, const posts_entry *entry) {
    if (posting_facts_goes_nowhere(facts, entry)) return true;
    if (facts->alerts == NULL || posting_alerts_lost_of(facts->alerts, entry->post_id) != NULL) return false;
    return posting_facts_lost_its_place(facts, entry);
}

bool posting_facts_only_the_place_changed(const posting_view_facts *facts, const posts_entry *entry) {
    const publications_record *sent = entry->state == EDITORIAL_POST_STALE_STATE ? posting_facts_own_pub(facts, entry) : NULL;
    posting_content_approval found;
    if (sent == NULL || sent->state != EDITORIAL_PUB_LIVE_STATE) return false;
    if (!posting_content_approval_of(facts->content, entry->post_id, &found)) return false;
    return found.lost_why == POSTING_APPROVAL_SETUP_CHANGED && found.place_moved != 0;
}

static approval_words_post words_post(const posting_view_facts *facts, const posts_entry *entry) {
    return (approval_words_post){.content = facts->content, .post_id = entry->post_id, .channel = entry->channel, .state = entry->state};
}

void posting_facts_put_nowhere_note(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const approval_words_post post = words_post(facts, entry);
    approval_words_put_nowhere_note(buf, &post);
}

void posting_facts_put_nowhere_row(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    const approval_words_post post = words_post(facts, entry);
    week_batch_counts week;
    posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    if (entry->state == EDITORIAL_POST_STALE_STATE) approval_words_nowhere_again(buf, &post);
    else if (posting_facts_own_pub(facts, entry) != NULL) approval_words_nowhere_too_late(buf, &post);
    else if (posting_view_facts_post_held(facts, entry, &week)) approval_words_nowhere_held(buf, &post);
    else approval_words_nowhere_step(buf, &post);
    posting_view_buf_mark_step(buf, "route_ids_set");
    posting_names_append_tail(buf, facts, entry, " channel_name=");
    posting_lines_put_row_end(buf);
}

void posting_view_put_nowhere_alert(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    int64_t due_utc = 0;
    posting_view_buf_id(buf, "alert kind=no_destination subject=", entry->post_id);
    posting_view_buf_cstr(buf, " severity=person");
    if (facts->schedule != NULL && schedule_due_utc(facts->schedule, entry->post_id, &due_utc)) {
        (void)posting_names_append_time(buf, facts, due_utc, " planned=");
    }
    posting_facts_put_nowhere_row(buf, facts, entry);
}

static bool lost_its_place(const posts_entry *entry, const live_words_case *item) {
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return item->is_ended != 0 && item->is_moved == SENT_PLACE_MOVED && (item->is_typed | item->is_begun) == 0;
}

bool posting_facts_put_nowhere_change(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const publications_record *old = publications_by_id(facts->pubs, record->subject);
    const posts_entry *entry = old == NULL ? NULL : posts_find(facts->posts, old->post_id);
    uint16_t route_id = 0;
    live_words_case item;
    if (entry == NULL) return false;
    item = posting_facts_live_case(facts, record);
    if (!lost_its_place(entry, &item)) return false;
    if (!posting_content_change_has_no_place(facts->content, entry->post_id, &route_id)) return false;
    approval_words_nowhere_change(buf, entry->channel, route_id);
    posting_view_buf_mark_step(buf, "route_ids_set");
    (void)posting_names_append_time(buf, facts, old->live_utc, " at ");
    posting_view_buf_cstr(buf, "; then call edit and approve, and Simple changes the old post");
    return true;
}
