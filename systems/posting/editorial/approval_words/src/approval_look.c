#include "systems/posting/editorial/approval_words/src/approval_look.h"

enum { APPROVAL_WORDS_AFTER_LOOK_RESERVE = 4608 };

static core_str_t look_event_title(const approval_words_post *post) {
    const posting_content_event *event = posting_lines_event(post->content, post->event_id);
    if (event == NULL || event->has_name == 0u || event->name_len == 0u) return (core_str_t){NULL, 0u};
    return (core_str_t){event->name, event->name_len};
}

static void look_put_lines(posting_view_buf *buf, const text_look_out *look, core_str_t text) {
    posting_view_buf_cstr(buf, "look: ");
    text_look_say_sum(look, buf);
    posting_view_buf_raw(buf, "\n", 1u);
    for (uint32_t index = 0u; index < look->find_count; index++) {
        posting_view_buf_cstr(buf, "look: ");
        text_look_say(&look->finds[index], text, buf);
        posting_view_buf_raw(buf, "\n", 1u);
    }
}

static bool look_has_room(const posting_view_buf *buf, size_t text_len) {
    size_t reserve = APPROVAL_WORDS_AFTER_LOOK_RESERVE;
    if (buf->overflow || buf->used > buf->cap) return false;
    if (text_len > SIZE_MAX - reserve) return false;
    return buf->cap - buf->used >= text_len + reserve;
}

static void look_say_hint(posting_view_buf *buf, const approval_words_post *post, core_str_t text,
                          text_look_out *look_room) {
    text_look_ask ask = {.text = text, .title = look_event_title(post)};
    size_t saved_used = buf->used;
    bool saved_overflow = buf->overflow;
    text_look_find(&ask, look_room);
    if (look_room->find_count == 0u) return;
    look_put_lines(buf, look_room, text);
    if (!look_has_room(buf, text.len)) {
        buf->used = saved_used;
        buf->overflow = saved_overflow;
    }
}

void approval_words_show_look(posting_view_buf *buf, const approval_words_post *post, core_str_t text,
                              text_look_out *look_room) {
    if (approval_words_show_top(buf, post, text) && look_room != NULL) {
        look_say_hint(buf, post, text, look_room);
    }
    approval_words_show_rest(buf, post);
}
