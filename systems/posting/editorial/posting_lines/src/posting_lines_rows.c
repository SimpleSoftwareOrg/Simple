#include <string.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

bool posting_view_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_view_narrow_u8(uint32_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

int64_t posting_view_utc(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

void posting_view_put_past_end(posting_view_buf *buf, size_t offset, size_t total) {
    posting_view_buf_cstr(buf, "no rows at offset=");
    posting_view_buf_u64(buf, offset);
    posting_view_buf_cstr(buf, "; the list has ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_put_more(posting_view_buf *buf, size_t left, size_t next_offset) {
    posting_view_buf_cstr(buf, "more=");
    posting_view_buf_u64(buf, left);
    posting_view_buf_cstr(buf, " offset=");
    posting_view_buf_u64(buf, next_offset);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_view_put_look_first(posting_view_buf *buf, core_str_t number, posting_lines_look how) {
    const bool is_known = number.ptr != NULL && number.len > 0u;
    posting_view_buf_cstr(buf, how == POSTING_LINES_LOOK_STEP ? "look first whether " : "Look first whether ");
    posting_view_buf_cstr(buf, is_known ? "message " : "the message with that number");
    if (is_known) posting_view_buf_plain(buf, number.ptr, number.len);
    posting_view_buf_cstr(buf, how == POSTING_LINES_LOOK_STEP ? " is this post, because its number was typed by hand" : " is this post");
    posting_view_buf_cstr(buf, "; if it is not, leave that message alone and find this post on the channel. Then ");
}

static bool lines_removed(const posting_lines_named *post) {
    if (post->is_withdrawn == 0) return false;
    return post->reason == EDITORIAL_WITHDRAW_EVENT_REMOVED || post->reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED;
}

core_str_t posting_lines_title(const posting_content_state *content, const posting_lines_named *post) {
    const posting_content_event *event = posting_lines_event(content, post->event_id);
    if (event != NULL) {
        if (event->has_name == 0 || event->name_len == 0 || event->name_len > CALENDAR_TEXT_MAX) return core_str_from_cstr("(no name)");
        return (core_str_t){event->name, event->name_len};
    }
    if (lines_removed(post)) return core_str_from_cstr("(event removed)");
    if (post->origin == EDITORIAL_ORIGIN_PERSON) return core_str_from_cstr("(written by a person)");
    return core_str_from_cstr("(event not known)");
}
