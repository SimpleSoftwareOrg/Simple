#include <string.h>

#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_length/posting_length.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    LINES_SERVICE_BOT = 1,
    LINES_SERVICE_BROADCAST = 2,
    LINES_SERVICE_BUSINESS = 3,
    LINES_SERVICE_SOCIAL_FEED = 4,
    LINES_SERVICE_PHOTO_NET = 5,
    LINES_LIMIT_BOT = 4096,
    LINES_LIMIT_BOT_PICTURE = 1024,
    LINES_LIMIT_BROADCAST = 7000,
    LINES_LIMIT_BROADCAST_PICTURE = 768,
    LINES_LIMIT_BUSINESS = 1500,
    LINES_LIMIT_SOCIAL_FEED = 63206,
    LINES_LIMIT_PHOTO_NET = 2200
};

static uint32_t posting_answer_lines_said_or(uint32_t said, uint32_t otherwise) {
    return said > 0u ? said : otherwise;
}

static uint32_t posting_answer_lines_least_of(uint32_t said, uint32_t most) {
    return said > 0u && said < most ? said : most;
}

static uint32_t posting_answer_lines_limit_of(const editorial_channel_desc *desc, bool has_picture) {
    const uint32_t said = has_picture ? desc->caption_max_chars : desc->text_max_chars;
    switch (desc->service) {
    case LINES_SERVICE_BOT: return posting_answer_lines_least_of(said, has_picture ? LINES_LIMIT_BOT_PICTURE : LINES_LIMIT_BOT);
    case LINES_SERVICE_BROADCAST:
        return posting_answer_lines_said_or(said, has_picture ? LINES_LIMIT_BROADCAST_PICTURE : LINES_LIMIT_BROADCAST);
    case LINES_SERVICE_BUSINESS: return LINES_LIMIT_BUSINESS;
    case LINES_SERVICE_SOCIAL_FEED: return posting_answer_lines_said_or(said, LINES_LIMIT_SOCIAL_FEED);
    case LINES_SERVICE_PHOTO_NET:
        return posting_answer_lines_said_or(desc->caption_max_chars,
                                            posting_answer_lines_said_or(desc->text_max_chars, LINES_LIMIT_PHOTO_NET));
    default: return UINT32_MAX;
    }
}

const char *posting_answer_lines_too_long_why(void) {
    return goes_out_words(GOES_OUT_TOO_LONG);
}

lost_words_step posting_answer_lines_too_long_step(uint8_t state) {
    if (state == EDITORIAL_POST_DRAFT) {
        return (lost_words_step){.action = "edit", .todo = "call edit, then approve it (shorten the text first)"};
    }
    if (state == EDITORIAL_POST_STALE_STATE) {
        return (lost_words_step){.action = "edit", .todo = "call edit, then approve and schedule it (shorten the text first)"};
    }
    return (lost_words_step){.action = "withdraw",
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

static void posting_answer_lines_put_counts(posting_view_buf *buf, const editorial_channel_desc *desc,
                                            core_str_t text, bool has_picture) {
    uint64_t units = 0u;
    uint32_t limit = posting_answer_lines_limit_of(desc, has_picture);
    if (!posting_length_units(desc->service, text, &units) || units <= limit) return;
    posting_view_buf_cstr(buf, " (");
    posting_view_buf_u64(buf, units);
    posting_view_buf_cstr(buf, " characters, the channel takes ");
    posting_view_buf_u64(buf, limit);
    posting_view_buf_cstr(buf, ")");
}

void posting_answer_lines_refuse_too_long(posting_view_buf *buf, const posting_content_state *content,
                                          const posts_entry *entry, core_str_t text) {
    posting_content_channel found;
    posting_view_buf_cstr(buf, "Refused: ");
    posting_view_buf_cstr(buf, goes_out_words(GOES_OUT_TOO_LONG));
    if (content != NULL && entry != NULL && posting_content_channel_of(content, entry->channel, &found) &&
        found.has_desc != 0u) {
        posting_answer_lines_put_counts(buf, &found.desc, text, entry->image_count > 0u);
    }
    posting_view_buf_cstr(buf, ". Call edit with a shorter text.");
}

void posting_answer_lines_put_too_long_row(posting_view_buf *buf, const posts_entry *entry) {
    const lost_words_step step = posting_answer_lines_too_long_step(entry->state);
    posting_view_buf_cstr(buf, posting_answer_lines_too_long_why());
    posting_answer_lines_put_step(buf, &step, entry->post_id);
}

lost_words_step posting_answer_lines_plan_step(const posting_content_state *content, const posts_entry *entry,
                                               posting_content_approval *found, lost_words_step step) {
    approval_words_post post;
    if (found == NULL || entry->state != EDITORIAL_POST_APPROVED_STATE || strcmp(step.action, "schedule") != 0) {
        return step;
    }
    if (!posting_content_approval_of(content, entry->post_id, found)) return step;
    post = (approval_words_post){.content = content, .post_id = entry->post_id, .event_id = entry->event_id,
                                 .revision = entry->revision, .channel = entry->channel, .state = entry->state,
                                 .reason = entry->reason};
    if (approval_words_may_plan(&post, found)) return step;
    if (found->send_why == POSTING_APPROVAL_OLD_CAME) {
        return (lost_words_step){.action = "show", .todo = "look at it with show, then approve it again for that message"};
    }
    if (found->send_why == POSTING_APPROVAL_NO_TEXT) return posting_answer_lines_too_long_step(EDITORIAL_POST_DRAFT);
    return (lost_words_step){.action = "withdraw", .todo = "call withdraw, then edit, approve and schedule"};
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
                          ? "its day is a quiet day"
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

void posting_answer_lines_leaving_notice(posting_view_buf *buf, const posting_answer_lines_leaving_wait *wait) {
    posting_view_buf_cstr(buf, "the message is still online, its deletion waits: ");
    posting_view_buf_cstr(buf, change_held_words(wait->why));
    posting_lines_put_leaving_step(buf, wait->pub_id, wait->asks_nothing != 0u, wait->goes_alone != 0u);
}

bool posting_answer_lines_put_edit_tail(posting_view_buf *buf, const text_signs_found *signs,
                                        const editorial_posting_edit_blob *event, core_str_t text) {
    if (signs->tabs + signs->breaks == 0u) {
        posting_fields_format_hex(event->blob_hash, EDITORIAL_HASH_BYTES, buf->data);
        buf->used = 64u;
        return true;
    }
    approval_words_put_changed_text(buf, signs, text);
    return false;
}

void posting_answer_lines_put_wait_missing(posting_view_buf *buf, const lost_words_step *step,
                                           const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t count) {
    lost_words_put_action(buf, step, post_id);
    posting_lines_put_missing(buf, count, post_id, strcmp(step->action, "approve") == 0);
}

void posting_answer_lines_put_lost_do(posting_view_buf *buf, const lost_words_step *step) {
    posting_lines_put_row_end(buf);
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, "do: ", step->todo);
    posting_view_buf_mark_step(buf, step->action);
}

uint8_t posting_answer_lines_refuse_edit_head(posting_view_buf *buf, const posting_content_state *content,
                                              const editorial_post_drafted *fact, core_str_t text) {
    if (fact->image_count != 0u && approval_words_no_new_picture(buf, content, fact->post_id)) {
        return POSTING_REASON_APPROVAL_REFUSED;
    }
    if (posting_length_caption_over(content, fact, text.ptr, buf)) return POSTING_REASON_TOO_LONG;
    return POSTING_REASON_OK;
}

void posting_answer_lines_put_not_sent_head(posting_view_buf *buf, const posting_alert_record *record,
                                            bool is_lost) {
    posting_view_buf_part(buf, POSTING_PART_OTHER, is_lost ? "plan lost" : "not sent");
    (void)record;
}

void posting_answer_lines_append_stamp(posting_view_buf *buf, int64_t stamp_us) {
    posting_view_buf_part(buf, POSTING_PART_OTHER, " ts=");
    posting_view_buf_i64(buf, stamp_us / 1000000);
}
