#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_length/posting_length.h"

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

uint8_t posting_answer_lines_refuse_edit_head(posting_view_buf *buf, const posting_content_state *content,
                                              const posting_answer_lines_edit *edit) {
    if (edit->is_new_picture && approval_words_no_new_picture(buf, content, edit->fact->post_id)) {
        return POSTING_REASON_APPROVAL_REFUSED;
    }
    if (posting_length_caption_over(content, edit->fact, edit->text, buf)) return POSTING_REASON_TOO_LONG;
    return POSTING_REASON_OK;
}
