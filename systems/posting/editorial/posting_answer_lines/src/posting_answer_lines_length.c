#include "lib/base/core/hex.h"
#include "lib/base/core/str.h"
#include "lib/base/core/units.h"
#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_length/posting_length.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

const char *posting_answer_lines_too_long_why(void) {
    return goes_out_words(GOES_OUT_TOO_LONG);
}

lost_words_step posting_answer_lines_too_long_step(uint8_t state) {
    if (state == EDITORIAL_POST_DRAFT) {
        return (lost_words_step){.action = "edit", .todo = "call edit, then approve it (shorten the text first)"};
    }
    if (state == EDITORIAL_POST_STALE_STATE) {
        return (lost_words_step){.action = "edit", .names_a_day = 1u,
         .sends = POSTING_SENDS, .todo = "call edit, then approve and schedule it (shorten the text first)"};
    }
    return (lost_words_step){.action = "withdraw", .names_a_day = 1u, .sends = POSTING_SENDS,
                             .todo = "call withdraw, then edit with a shorter text, approve and schedule it"};
}

bool posting_answer_lines_text_too_long(const posting_content_state *content, const posts_entry *entry,
                                        core_str_t text, uint8_t pub_mode) {
    posting_content_channel found;
    uint64_t units = 0u;
    if (content == NULL || entry == NULL || text.len == 0u) return false;
    if (pub_mode == EDITORIAL_MODE_MANUAL || pub_mode == EDITORIAL_MODE_DESK) return false;
    if (!posting_content_channel_of(content, entry->channel, &found) || found.has_desc == 0u) return false;
    if (found.desc.mode != EDITORIAL_MODE_API) return false;
    if (!posting_length_units(found.desc.service, text, &units)) return false;
    return !goes_out_text_fits(&found.desc, text, entry->image_count > 0u);
}

void posting_answer_lines_fill_too_long(const posting_content_state *content, const posts_entry *entry, core_str_t text,
                                        answer_words_item *item) {
    posting_content_channel found;
    uint64_t units = 0u;
    if (content == NULL || entry == NULL || !posting_content_channel_of(content, entry->channel, &found)) return;
    if (found.has_desc == 0u || !posting_length_units(found.desc.service, text, &units) || units > UINT32_MAX) return;
    item->count = units & UINT32_MAX;
    item->most = goes_out_text_limit(&found.desc, entry->image_count > 0u);
}

void posting_answer_lines_refuse_too_long(posting_view_buf *buf, const posting_content_state *content,
                                          const posts_entry *entry, core_str_t text) {
    answer_words_item item = {0};
    posting_answer_lines_fill_too_long(content, entry, text, &item);
    posting_view_buf_cstr(buf, "Refused: ");
    answer_words_too_long(buf, item.count, item.most);
}

void posting_answer_lines_put_too_long_row(posting_view_buf *buf, const posts_entry *entry) {
    const lost_words_step step = posting_answer_lines_too_long_step(entry->state);
    posting_view_buf_cstr(buf, posting_answer_lines_too_long_why());
    posting_answer_lines_put_step(buf, &step, entry->post_id);
}

lost_words_step posting_answer_lines_plan_step(const posting_content_state *content, const posts_entry *entry,
                                               posting_content_approval *found, lost_words_step step) {
    approval_words_post post;
    if (found == NULL || entry->state != EDITORIAL_POST_APPROVED_STATE || !core_str_same(step.action, "schedule")) {
        return step;
    }
    if (!posting_content_approval_of(content, entry->post_id, found)) return step;
    post = (approval_words_post){.content = content, .post_id = entry->post_id, .event_id = entry->event_id,
                                 .revision = entry->revision, .channel = entry->channel, .state = entry->state,
                                 .reason = entry->reason};
    if (approval_words_may_plan(&post, found)) return step;
    if (found->send_why == POSTING_APPROVAL_OLD_CAME) {
        return (lost_words_step){.action = "show", .sends = POSTING_SENDS, .todo = "look at it with show, then approve it again for that message"};
    }
    if (found->send_why == POSTING_APPROVAL_NO_TEXT) return posting_answer_lines_too_long_step(EDITORIAL_POST_DRAFT);
    return (lost_words_step){.action = "withdraw", .names_a_day = 1u, .sends = POSTING_SENDS,
                             .todo = "call withdraw, then edit, approve and schedule"};
}

approval_words_will posting_answer_lines_refuse_will(uint8_t why, bool may, bool is_too_long) {
    return (approval_words_will){.kind = APPROVAL_WORDS_CANNOT,
                                 .why = why,
                                 .is_lost = may && why == POSTING_REASON_APPROVAL_REFUSED ? 1u : 0u,
                                 .is_channel_too_long = why == POSTING_REASON_TOO_LONG && is_too_long ? 1u : 0u};
}

void posting_answer_lines_put_text_refusal(posting_view_buf *buf, const posting_content_state *content,
                                           const posts_entry *entry, const answer_words_refusal *refusal) {
    if (refusal->reason == POSTING_REASON_TOO_LONG) {
        posting_answer_lines_refuse_too_long(buf, content, entry, refusal->text);
        return;
    }
    answer_words_text_refusal(buf, refusal);
}

bool posting_answer_lines_is_text_reason(uint8_t reason) {
    return reason == POSTING_REASON_RESTRICTED_TERM || reason == POSTING_REASON_FORBIDDEN_PRICE ||
           reason == POSTING_REASON_TOO_LONG;
}

void posting_answer_lines_put_quiet_row(posting_view_buf *buf, uint8_t state,
                                        const uint8_t post_id[EDITORIAL_ID_BYTES], const lost_words_step *step) {
    const char *why = state == EDITORIAL_POST_APPROVED_STATE
                          ? "every day until its event starts is a quiet day"
                          : "its day became a quiet day after its time was set, so it does not go out on that day";
    posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=", why);
    posting_answer_lines_put_step(buf, step, post_id);
}

const char *posting_answer_lines_alert_action_step(posting_view_buf *buf, const posting_parts *parts,
                                                   const posting_alert_record *refused) {
    core_str_t action;
    posting_view_buf_part_end(buf);
    action = posting_view_buf_part_of(buf, POSTING_PART_ACTION);
    if (action.len == 0u && (parts->flags & POSTING_PARTS_FLAG_ACTION_MARKED) != 0u) {
        const char *name = posting_alerts_action(refused->kind, refused->reason, posting_alerts_has_post(refused)).name;
        if (name != NULL) action = core_str_from_cstr(name);
    }
    return posting_lines_action_named(action);
}

void posting_answer_lines_put_wait_head(posting_view_buf *buf, const posting_answer_lines_wait_head *head) {
    if (head->pub_id != NULL) posting_lines_put_wait_ids(buf, head->pub_id, head->post_id);
    else posting_view_buf_id(buf, "post ", head->post_id);
    posting_lines_put_wait_head(buf, head->revision, head->channel, head->state);
}

static const char *leaving_action(change_held_why why) {
    if (why == CHANGE_HELD_NO_KEY) return "show";
    return why == CHANGE_HELD_DISABLED ? "channel_set" : "switch_set";
}

static const char *leaving_todo(change_held_why why) {
    if (why == CHANGE_HELD_NO_KEY) return "put the key for this channel in place on the server";
    return why == CHANGE_HELD_DISABLED ? "enable the channel again, then switch it on with switch_set" : "switch publishing on with switch_set";
}

void posting_answer_lines_step_leaving(posting_view_buf *buf, const posting_answer_lines_leaving_wait *wait) {
    if (wait->asks_nothing != 0u || wait->goes_alone == 0u) {
        posting_lines_put_leaving_step(buf, wait->pub_id, wait->asks_nothing != 0u);
        return;
    }
    if (posting_view_buf_put_read_step(buf)) return;
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, leaving_action(wait->why));
    posting_view_buf_part(buf, POSTING_PART_CHANNEL, " channel=");
    posting_view_buf_u64(buf, wait->channel);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    if ((buf->shut & (buf->shut - 1u)) != 0u) posting_view_buf_put_closed(buf);
    else posting_view_buf_cstr(buf, leaving_todo(wait->why));
    posting_view_buf_cstr(buf, ": then Simple deletes it by itself, and all that waits goes out too");
    posting_view_buf_mark_step(buf, leaving_action(wait->why));
}

void posting_answer_lines_leaving_notice(posting_view_buf *buf, const posting_answer_lines_leaving_wait *wait) {
    posting_view_buf_cstr(buf, "the message is still online, its deletion waits: ");
    posting_view_buf_cstr(buf, change_held_words(wait->why));
    posting_answer_lines_step_leaving(buf, wait);
}

bool posting_answer_lines_put_edit_tail(posting_view_buf *buf, const text_signs_found *signs,
                                        const editorial_posting_edit_blob *event, core_str_t text) {
    if (signs->tabs + signs->breaks == 0u) {
        posting_fields_format_hex(event->blob_hash, EDITORIAL_HASH_BYTES, buf->data);
        buf->used = EDITORIAL_HASH_BYTES * CORE_HEX_SIGNS_OF_BYTE;
        return true;
    }
    approval_words_put_changed_text(buf, signs, text);
    return false;
}

void posting_answer_lines_put_wait_missing(posting_view_buf *buf, const lost_words_step *step,
                                           const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t count) {
    lost_words_put_action(buf, step, post_id);
    posting_lines_put_missing(buf, count, post_id, core_str_same(step->action, "approve"));
}

void posting_answer_lines_put_lost_do(posting_view_buf *buf, const lost_words_step *step) {
    posting_lines_put_row_end(buf);
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, "do: ", step->todo);
    posting_view_buf_mark_step(buf, step->action);
}

uint8_t posting_answer_lines_refuse_edit_head(posting_view_buf *buf, const posting_content_state *content,
                                              const posting_answer_lines_edit *edit) {
    if (edit->is_new_picture && approval_words_no_new_picture(buf, content, edit->fact->post_id)) {
        return POSTING_REASON_APPROVAL_REFUSED;
    }
    if (posting_length_caption_over(content, edit->fact, edit->text, buf)) return POSTING_REASON_TOO_LONG;
    return POSTING_REASON_OK;
}

void posting_answer_lines_append_stamp(posting_view_buf *buf, int64_t stamp_us) {
    posting_view_buf_part(buf, POSTING_PART_OTHER, " ts=");
    posting_view_buf_i64(buf, stamp_us / CORE_MICROS_PER_SECOND);
}
