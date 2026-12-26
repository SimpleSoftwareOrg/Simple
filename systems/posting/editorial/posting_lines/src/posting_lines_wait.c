#include "systems/posting/editorial/posting_lines/posting_lines.h"

bool posting_lines_text_is_kept(uint8_t post_state) {
    return post_state == EDITORIAL_POST_APPROVED_STATE || post_state == EDITORIAL_POST_SCHEDULED_STATE;
}

void posting_view_put_no_step(posting_view_buf *buf, const char *label, const char *note, const char *end) {
    if (note == NULL) return;
    posting_view_buf_part(buf, POSTING_PART_DO, label);
    posting_view_buf_cstr(buf, note);
    posting_view_buf_mark_step(buf, "none");
    if (end != NULL && end[0] != '\0') posting_view_buf_part_end(buf);
    posting_view_buf_cstr(buf, end);
}

void posting_lines_put_text(posting_view_buf *buf, const char *label, core_str_t value) {
    posting_view_buf_part(buf, POSTING_PART_OTHER, label);
    posting_view_buf_plain(buf, value.ptr, value.len);
}

void posting_lines_put_wait_head(posting_view_buf *buf, uint32_t revision, uint8_t channel, const char *state) {
    posting_view_buf_part(buf, POSTING_PART_OTHER, " rev=");
    posting_view_buf_u64(buf, revision);
    posting_view_buf_part(buf, POSTING_PART_OTHER, " ch=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_part(buf, POSTING_PART_OTHER, " state=");
    posting_view_buf_cstr(buf, state);
}

void posting_lines_put_wait_ids(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_id(buf, "pub ", pub_id);
    posting_view_buf_part(buf, POSTING_PART_OTHER, " post=");
    posting_view_buf_hex(buf, post_id, EDITORIAL_ID_BYTES);
}

void posting_lines_put_todo(posting_view_buf *buf, core_str_t typed_number, const char *todo) {
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    if (typed_number.len > 0u) posting_view_put_look_first(buf, typed_number, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, todo);
}

void posting_lines_put_missing(posting_view_buf *buf, uint32_t count, const uint8_t post_id[EDITORIAL_ID_BYTES],
                               bool is_approve) {
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, "this post is approved already and waits for ");
    if (count > 1u) {
        posting_view_buf_u64(buf, count);
        posting_view_buf_cstr(buf, " other posts of the week, first for ");
    }
    posting_view_buf_id(buf, "post ", post_id);
    posting_view_buf_cstr(buf, is_approve ? ": approve that one, or withdraw it"
                                          : ": do first what its own row says, or withdraw it");
    posting_view_buf_mark_step(buf, "none");
}

void posting_lines_put_leaving_step(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                    bool asks_nothing, bool goes_alone) {
    if (asks_nothing) {
        posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
        posting_view_buf_cstr(buf, "none");
        posting_view_buf_part(buf, POSTING_PART_DO, " do=");
        posting_view_buf_cstr(buf, "nothing: Simple deletes it by itself after the pause; if it cannot wait, delete it there by hand");
        posting_view_buf_mark_step(buf, "none");
        return;
    }
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, "resolve");
    posting_view_buf_part(buf, POSTING_PART_PUB, " pub_id=");
    posting_view_buf_hex(buf, pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, "delete it there by hand, then call resolve with outcome not_online");
    posting_view_buf_mark_step(buf, "resolve");
    if (!goes_alone) return;
    posting_view_buf_cstr(buf, "; or let the channel run again: then Simple deletes it by itself, and all that waits goes out too");
}

const char *posting_lines_gone_todo(bool is_lost, bool spares_new) {
    static const char *const TODO[2][2] = {
        {"delete it there by hand, then call resolve with outcome not_online; until then it counts as online",
         "delete the old message there by hand, then call resolve with outcome not_online; do not call withdraw, it takes down the new text"},
        {"look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online; until then it"
         " counts as online",
         "look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online; do not call"
         " withdraw, it takes down the new text"}};
    return TODO[is_lost ? 1 : 0][spares_new ? 1 : 0];
}

const char *posting_lines_too_late_todo(void) {
    return "nothing, this row ends with the event";
}

void posting_lines_put_too_late(posting_view_buf *buf) {
    posting_view_buf_part_cstr(buf, POSTING_PART_REASON, " reason=", "not sent: the event has begun");
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "none");
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", posting_lines_too_late_todo());
    posting_view_buf_mark_step(buf, "none");
}

void posting_lines_put_quiet_note(posting_view_buf *buf) {
    posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, " quiet_day=",
                               "today became a quiet day, so this post does not go out unless that is taken back: "
                               "withdraw it, or let it go another day");
}

void posting_lines_put_row_end(posting_view_buf *buf) {
    posting_view_buf_part_end(buf);
    posting_view_buf_raw(buf, "\n", 1u);
}
