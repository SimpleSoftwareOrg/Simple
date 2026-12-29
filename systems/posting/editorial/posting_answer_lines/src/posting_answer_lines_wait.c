#include "lib/base/core/str.h"
#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/channel_side/channel_side.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

void posting_answer_lines_fill_need_pictures(const posting_content_state *content, const posts_entry *entry,
                                             need_words_post *post) {
    posting_content_channel channel;
    posting_picture_form_text refused;
    if (posting_answer_lines_changes_a_live_post(content, entry)) return;
    if (posting_content_channel_of(content, entry->channel, &channel) && channel.has_desc != 0) {
        post->pictures_least = channel.desc.image_min;
    }
    if (post->pictures < post->pictures_least && posting_lines_event(content, entry->event_id) == NULL) {
        post->no_event = 1u;
    }
    if (entry->state != EDITORIAL_POST_DRAFT) return;
    refused = posting_picture_form_words(approval_words_picture_form(content, entry->post_id));
    post->picture_refused = refused.start;
    post->picture_format = refused.rest;
}

bool posting_answer_lines_is_kept(const drafting_state *drafting, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_STALE_STATE || entry->origin != EDITORIAL_ORIGIN_PERSON) return false;
    if (entry->reason != EDITORIAL_STALE_EVENT_CHANGED && entry->reason != EDITORIAL_STALE_RULE_CHANGED) return false;
    return drafting_event_find(drafting, entry->event_id) != NULL;
}

void posting_answer_lines_pack_instruction(posting_view_buf *buf, bool is_ahead) {
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", need_words_pack(is_ahead));
    posting_view_buf_mark_step(buf, "manual_posted");
}

void posting_answer_lines_put_held_reason_head(posting_view_buf *buf, uint32_t approved, uint32_t total) {
    posting_view_buf_part(buf, POSTING_PART_REASON, " reason=");
    posting_when_put_held(buf, approved, total);
}

void posting_answer_lines_halted_deletion_row(posting_view_buf *buf, const posting_content_state *content,
                                              const posting_alert_record *record) {
    posting_alerts_put_halted_deletion(buf, record);
    posting_answer_lines_put_halted_bot(buf, content, record);
    posting_view_buf_mark_action(buf, posting_alerts_action(record->kind, record->reason,
                                                              posting_alerts_has_post(record)).name);
}

bool posting_answer_lines_put_wait_step_part(posting_view_buf *buf, const lost_words_step *step,
                                             const posts_entry *entry) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", step->action);
    if (step->pub_id != NULL) posting_view_buf_part_id(buf, POSTING_PART_PUB, " pub_id=", step->pub_id);
    return entry->state == EDITORIAL_POST_STALE_STATE && entry->reason == EDITORIAL_STALE_RULE_CHANGED;
}

bool posting_answer_lines_begun_step(const posting_alert_record *record, bool is_ahead, lost_words_step *step) {
    const bool is_gone = record->kind == POSTING_ALERT_POST_GONE;
    if ((!is_gone && record->kind != POSTING_ALERT_REJECTED_AFTER) || is_ahead) return false;
    *step = (lost_words_step){.action = "show", .todo = need_words_do(need_words_after_live(is_gone, true))};
    return true;
}

posting_answer_lines_need_out posting_answer_lines_need_out_of(const need_words_post *post,
                                                               const posting_answer_lines_labels *labels,
                                                               uint8_t need) {
    return (posting_answer_lines_need_out){
        .post = post,
        .why_label = labels->why,
        .step_label = labels->step,
        .end = labels->end,
        .why_part = posting_answer_lines_label_part(labels->why),
        .step_part = posting_answer_lines_label_part(labels->step),
        .need = need,
        .is_show = labels->is_show ? 1u : 0u,
    };
}

void posting_answer_lines_put_not_changed_words(posting_view_buf *buf, bool is_by_hand) {
    if (is_by_hand) posting_view_buf_cstr(buf, "this channel is worked by hand, so ");
    posting_view_buf_cstr(buf, "Simple did not change this post: the old text is still online, unless the message is gone");
}

lost_words_step posting_answer_lines_quiet_step(void) {
    return (lost_words_step){.action = "withdraw", .names_a_day = 1u, .sends = POSTING_SENDS,
                             .todo = "withdraw it, or schedule it for a day that is not quiet"};
}

lost_words_step posting_answer_lines_quiet_all_step(void) {
    return (lost_words_step){.action = "withdraw",
                             .todo = "withdraw it; every day left before the event is a quiet day"};
}

const char *posting_answer_lines_planned_all_quiet_todo(bool is_too_long) {
    if (is_too_long) {
        return "withdraw it, shorten the text with edit, then approve it; every day left before the event is a quiet day";
    }
    return "withdraw it, change the text with edit, then approve it; every day left before the event is a quiet day";
}

bool posting_answer_lines_held_names_a_day(held_words_row row) {
    return row == HELD_WORDS_NO_CHANGE || row == HELD_WORDS_NO_WAY || row == HELD_WORDS_BY_A_PERSON || row == HELD_WORDS_HIDDEN ||
           row == HELD_WORDS_SEND_REFUSED || row == HELD_WORDS_FREE || row == HELD_WORDS_STALE_PUBLIC || row == HELD_WORDS_OLDER_PACK;
}

const char *posting_answer_lines_all_quiet_todo(const lost_words_step *step) {
    const char *action = step->action;
    if (action == NULL || step->todo == NULL || step->names_a_day == 0u) return step->todo;
    if (core_str_same(action, "edit")) {
        return "look at it with show, then call edit and approve it; every day left before the event is a quiet day; or withdraw it";
    }
    if (core_str_same(action, "approve")) {
        return "look at it with show, then approve it; every day left before the event is a quiet day; or withdraw it";
    }
    if (core_str_same(action, "withdraw")) {
        return "call withdraw, then edit and approve; every day left before the event is a quiet day";
    }
    return "every day left before the event is a quiet day; or withdraw it";
}

uint8_t posting_answer_lines_after_live_state(const posting_alert_record *after, bool has_typed,
                                              const uint8_t **out_gone) {
    if (after == NULL) return NEED_WORDS_MESSAGE_FINE;
    if (out_gone != NULL && after->kind == POSTING_ALERT_POST_GONE) *out_gone = after->subject;
    if (after->kind == POSTING_ALERT_POST_GONE && has_typed) return NEED_WORDS_MESSAGE_FINE;
    return after->kind == POSTING_ALERT_POST_GONE ? NEED_WORDS_MESSAGE_GONE : NEED_WORDS_MESSAGE_REJECTED;
}

const posting_answer_lines_labels *posting_answer_lines_need_labels(bool is_picture) {
    static const posting_answer_lines_labels wait_labels = {.why = " reason=", .step = " do="};
    static const posting_answer_lines_labels picture_labels = {.why = " do=", .step = "; "};
    return is_picture ? &picture_labels : &wait_labels;
}

void posting_answer_lines_failed_show(posting_view_buf *buf, const failed_words_case *item,
                                      uint8_t state, bool is_too_long) {
    failed_words_case shown = *item;
    const lost_words_step step = posting_answer_lines_too_long_step(state);
    if (is_too_long) shown.told = core_str_from_cstr(posting_answer_lines_too_long_why());
    failed_words_put_show(buf, &shown, &step);
}

lost_words_step posting_answer_lines_hand_step(const posting_content_state *content,
                                               const uint8_t post_id[EDITORIAL_ID_BYTES],
                                               const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_unsent) {
    if (!is_unsent || !posting_out_way_is_free(content, post_id)) return (lost_words_step){0};
    return (lost_words_step){.action = "resolve", .pub_id = pub_id,
                             .todo = "post it there by hand, show has the text and the pictures; then call resolve with outcome"
                                     " \"online\"; or call withdraw if nobody shall post it"};
}

void posting_answer_lines_side_note(posting_view_buf *buf, const posting_content_state *content, uint8_t channel) {
    posting_view_buf_part_end(buf);
    channel_side_put_note(buf, content->channels[channel - 1u].mode_said, channel);
}

bool posting_answer_lines_state_closed(uint8_t state, bool has_missed, uint8_t phase) {
    if (has_missed) return phase == POSTING_PHASE_OVER;
    return state == EDITORIAL_POST_DRAFT || state == EDITORIAL_POST_STALE_STATE ||
           state == EDITORIAL_POST_APPROVED_STATE;
}

bool posting_answer_lines_state_too_late(const posts_entry *entry, bool can_correct, uint8_t phase) {
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_STALE_STATE) return false;
    if (entry->wanted_revision != entry->revision || can_correct) return false;
    return phase == POSTING_PHASE_BEGUN;
}

lost_words_step posting_answer_lines_missed_default(void) {
    return (lost_words_step){.action = "schedule", .names_a_day = 1u, .sends = posting_alerts_advice_sends(POSTING_ALERT_POST_MISSED),
                             .todo = posting_alerts_advice(POSTING_ALERT_POST_MISSED)};
}

uint8_t posting_answer_lines_entry_phase(const posting_content_state *content, const posts_entry *entry,
                                         int64_t now_utc) {
    const posting_content_event *event = posting_lines_event(content, entry->event_id);
    if (event == NULL || event->has_core == 0) {
        return posting_phase_of(posting_phase_start_of(entry->event_id, entry->event_start_utc), 0, now_utc);
    }
    return posting_phase_of(event->start_utc, event->end_utc, now_utc);
}

int64_t posting_answer_lines_entry_rank(const posting_content_state *content, const posts_entry *entry,
                                        int64_t now_utc) {
    const posting_content_event *event;
    posting_order_event span;
    if (entry == NULL) return POSTING_ORDER_UNDATED;
    event = posting_lines_event(content, entry->event_id);
    span.start_utc = event != NULL && event->has_core != 0 ? event->start_utc : entry->event_start_utc;
    span.end_utc = event != NULL && event->has_core != 0 ? event->end_utc : span.start_utc;
    if (posting_phase_never_starts(entry->event_id)) span.end_utc = INT64_MAX;
    return posting_order_rank(span, now_utc);
}
