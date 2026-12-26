#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/sent_words/sent_words.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

void posting_answer_lines_put_step(posting_view_buf *buf, const lost_words_step *step,
                                   const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    lost_words_put_action(buf, step, post_id);
    if (step->todo != NULL) posting_lines_put_todo(buf, step->typed_number, step->todo);
    posting_view_buf_mark_step(buf, step->action);
}

bool posting_answer_lines_mark_missed(posting_view_buf *buf, const posting_alert_record *record) {
    if (!posting_answer_lines_put_missed_action(buf, record)) return false;
    posting_view_buf_mark_step(buf, "schedule");
    return true;
}

bool posting_answer_lines_about_message(const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_UNKNOWN_GAVE_UP || record->kind == POSTING_ALERT_PUB_ATTENTION;
}

bool posting_answer_lines_is_refused_change(const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_PUB_ATTENTION && record->reason == POSTING_ALERT_REASON_CHANGE_REFUSED;
}

bool posting_answer_lines_is_waiting_draft(const posting_alert_record *record, const posts_entry *entry) {
    return record->kind == POSTING_ALERT_DRAFT_WAIT && entry->state == EDITORIAL_POST_DRAFT;
}

bool posting_answer_lines_about_text(const posting_alert_record *record, const posts_entry *entry) {
    if (record->kind == POSTING_ALERT_POST_FAILED || record->kind == POSTING_ALERT_POST_MISSED) return true;
    return record->kind == POSTING_ALERT_APPROVAL_LOST || posting_answer_lines_is_waiting_draft(record, entry);
}

bool posting_answer_lines_tells_a_changed_event(const posting_alert_record *record) {
    return live_words_covers(record->kind, record->reason) && record->reason == POSTING_ALERT_REASON_EVENT;
}

void posting_answer_lines_put_proposed(posting_view_buf *buf, const posting_when_plan *plan) {
    if (plan->kind == POSTING_WHEN_PLAN_NONE) return;
    posting_view_buf_part(buf, POSTING_PART_PROPOSED, " proposed=");
    posting_when_put_row(buf, plan);
}

lost_words_step posting_answer_lines_step_on_its_way(const posting_content_state *content,
                                                     const posts_entry *entry) {
    static const lost_words_step WAITS = {
        .action = "show",
        .todo = "nothing, the old post may still go out and is deleted first; after that the new text can be planned"};
    posting_content_approval found;
    if (!posting_lines_text_is_kept(entry->state) ||
        !posting_content_approval_of(content, entry->post_id, &found)) {
        return (lost_words_step){0};
    }
    return found.older_live == POSTING_CONTENT_LIVE_LEAVING ? WAITS : (lost_words_step){0};
}

bool posting_answer_lines_may_change_what_came(const posting_content_state *content, const posts_entry *entry) {
    posting_content_approval found;
    if (!posting_content_approval_of(content, entry->post_id, &found)) return false;
    return found.approve_again != 0 && found.lost_why == POSTING_APPROVAL_OLD_CAME;
}

bool posting_answer_lines_can_go_out_beside(const posting_content_state *content, const posts_entry *entry) {
    posting_content_approval found;
    if (entry == NULL || !posting_content_approval_of(content, entry->post_id, &found)) return true;
    if (found.event_why == POSTING_APPROVAL_EVENT_CANCELLED ||
        found.event_why == POSTING_APPROVAL_EVENT_GONE) {
        return false;
    }
    return posting_lines_text_is_kept(entry->state) || found.earlier_why != POSTING_APPROVAL_OLD_CAME;
}

bool posting_answer_lines_is_for_a_new_post(const posting_content_state *content, const posts_entry *entry) {
    posting_content_approval found;
    if (entry == NULL || posting_lines_text_is_kept(entry->state)) return true;
    return !posting_content_approval_of(content, entry->post_id, &found) || found.edits_live == 0;
}

void posting_answer_lines_put_right_event(posting_view_buf *buf, const posting_content_state *content,
                                          const posting_alert_record *record) {
    sent_words_event event;
    sent_words_read(content, record->subject, &event);
    sent_words_put_event(buf, &event, "; corrected, the post is for ");
}

bool posting_answer_lines_changes_a_live_post(const posting_content_state *content, const posts_entry *entry) {
    posting_content_approval found;
    return posting_content_approval_of(content, entry->post_id, &found) && found.edits_live != 0;
}
