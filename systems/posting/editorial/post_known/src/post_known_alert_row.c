#include <string.h>

#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/week_words/week_words.h"

live_words_case post_known_live_case(const post_known_books *books, const posting_alert_record *record, int64_t now_utc) {
    const posts_entry *entry = posts_find(books->posts, record->post_id);
    live_words_case item = {.reason = record->reason, .post_state = entry != NULL ? entry->state : 0u};
    item.is_kept = entry != NULL && post_known_is_kept(books, entry) ? 1u : 0u;
    item.is_begun = post_known_is_ahead(books, entry, now_utc) ? 0u : 1u;
    item.is_ended = post_known_change_is_ended(books, entry, record->channel);
    item.number = post_known_typed_number(books, record->subject);
    item.is_typed = item.number.len > 0u ? 1u : 0u;
    item.is_withdrawn = post_known_tells_withdrawal(books, record) ? 1u : 0u;
    item.is_apart = item.is_withdrawn != 0 && posting_answer_lines_is_for_a_new_post(books->content, entry) ? 1u : 0u;
    post_known_note_rights(books, &item, record);
    return item;
}

void post_known_put_live_action(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                const live_words_case *item) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", live_words_action(item));
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", record->post_id);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    live_words_do(buf, item);
    posting_view_buf_put_shut(buf, live_words_sends(item));
    posting_view_buf_mark_step(buf, live_words_mark(item));
    if (item->is_typed != 0 && item->can_edit != 0 && item->reason == POSTING_ALERT_REASON_EVENT) {
        posting_answer_lines_put_right_event(buf, books->content, record);
    }
}

void post_known_put_left_reason(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record) {
    const publications_record *old = publications_by_id(books->pubs, record->subject);
    posting_answer_lines_put_left_reason(buf, post_known_is_double(books, record),
                                         publications_remote_id(books->pubs, old));
}

static const char *why_without_a_name(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found = {0};
    const bool is_known = books->content != NULL && posting_content_approval_of(books->content, post_id, &found);
    const bool is_changed = is_known && (found.marks & POSTING_ROUTE_WEEK_CHANGED) != 0;
    return !is_changed && post_known_new_text_is_held(books, post_id) ? "the yes for its new text has ended" : "an event that it follows was changed";
}

void post_known_put_week_reason(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                int64_t now_utc) {
    const week_watch_state *week = books->alerts == NULL ? NULL : &books->alerts->week;
    const week_words_ask ask = {.post_id = record->post_id, .now_utc = now_utc, .lead = ""};
    if (record->reason == POSTING_ALERT_REASON_WEEK_LEFT_OUT) week_words_put_left_out(buf, week);
    else if (!week_words_put(buf, week, &ask)) posting_view_buf_cstr(buf, why_without_a_name(books, record->post_id));
    if (post_known_new_text_is_held(books, record->post_id)) posting_view_buf_cstr(buf, "; the old text is still online, the new one is not");
}

bool post_known_put_waiting_deletion(const post_known_books *books, posting_view_buf *buf,
                                     const posting_alert_record *record) {
    if (!post_known_halted_deletion(books, record)) return false;
    posting_answer_lines_halted_deletion_row(buf, books->content, record);
    return true;
}

bool post_known_has_live_words(const post_known_books *books, const posting_alert_record *record) {
    if (!posting_alerts_has_post(record)) return false;
    return post_known_is_left_typed(books, record) || live_words_covers(record->kind, record->reason);
}

static bool put_not_deleted(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                            int64_t now_utc) {
    if (posting_content_by_hand(books->content, record->channel) || post_known_live_case(books, record, now_utc).can_delete == 0) {
        return false;
    }
    posting_answer_lines_put_not_deleted(buf);
    return true;
}

static bool put_not_asked(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                          int64_t now_utc) {
    if (posting_answer_lines_is_refused_change(record)) return post_known_put_not_changed(books, buf, record);
    if (record->kind != POSTING_ALERT_PUB_ATTENTION || record->reason != POSTING_ALERT_REASON_CANNOT_DELETE) return false;
    return put_not_deleted(books, buf, record, now_utc);
}

bool post_known_put_typed_reason(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                 int64_t now_utc) {
    if (post_known_typed_number(books, record->subject).len == 0u) return put_not_asked(books, buf, record, now_utc);
    if (posting_answer_lines_is_refused_change(record)) live_words_typed_change(buf);
    else if (post_known_is_left_typed(books, record)) live_words_typed_left(buf);
    else if (record->kind == POSTING_ALERT_POST_GONE) live_words_typed_not_found(buf);
    else return false;
    return true;
}

bool post_known_put_settle_show(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    if (record->kind != POSTING_ALERT_APPROVAL_LOST || !posting_answer_lines_has_own_alert(books->alerts, pub_id)) return false;
    posting_answer_lines_put_settle_show(buf, record->post_id, pub_id);
    posting_view_buf_mark_step(buf, "show");
    return true;
}

bool post_known_is_about(const post_stand *stand, const posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_DRAFT_WAIT) return true;
    return record->kind == POSTING_ALERT_PUB_ATTENTION && stand->message != NULL &&
           memcmp(stand->message->pub_id, record->subject, EDITORIAL_ID_BYTES) == 0;
}
