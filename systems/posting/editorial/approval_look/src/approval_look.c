#include "systems/posting/editorial/approval_look/approval_look.h"

enum { APPROVAL_LOOK_RESERVE = 4608, APPROVAL_LOOK_MORE_LINE_BYTES = 40 };

static bool look_has_room(const posting_view_buf *buf, size_t text_len, size_t more) {
    size_t reserve = APPROVAL_LOOK_RESERVE + more;
    if (buf->overflow || buf->used > buf->cap) return false;
    if (text_len > SIZE_MAX - reserve) return false;
    return buf->cap - buf->used >= text_len + reserve;
}

static uint32_t look_put_lines(posting_view_buf *buf, const approval_look_text *look) {
    uint32_t covered = 0u;
    const uint32_t lines = approval_look_lines(look);
    for (uint32_t index = 0u; index < lines; index++) {
        const size_t used = buf->used;
        const bool overflow = buf->overflow;
        uint32_t places = 0u;
        posting_view_buf_cstr(buf, "look: ");
        places = approval_look_line(look, index, buf);
        posting_view_buf_raw(buf, "\n", 1u);
        if (!look_has_room(buf, look->text.len, APPROVAL_LOOK_MORE_LINE_BYTES)) {
            buf->used = used;
            buf->overflow = overflow;
            break;
        }
        covered += places;
    }
    return covered;
}

static void look_put_more(posting_view_buf *buf, uint32_t missing) {
    if (missing == 0u) return;
    posting_view_buf_cstr(buf, "look: and ");
    posting_view_buf_u64(buf, missing);
    posting_view_buf_cstr(buf, missing == 1u ? " more place\n" : " more places\n");
}

static void look_say_hint(posting_view_buf *buf, const approval_words_post *post, core_str_t text,
                          text_look_out *look_room) {
    text_look_ask ask = {.text = text};
    const approval_look_text look = {look_room, text, posting_content_image_base(post->content)};
    const size_t saved_used = buf->used;
    const bool saved_overflow = buf->overflow;
    uint32_t covered = 0u;
    text_look_find(&ask, look_room);
    if (approval_look_places(look_room) == 0u) return;
    text_look_say_sum(look_room, buf);
    posting_view_buf_raw(buf, "\n", 1u);
    covered = look_put_lines(buf, &look);
    look_put_more(buf, approval_look_places(look_room) - covered);
    if (!look_has_room(buf, text.len, 0u)) {
        buf->used = saved_used;
        buf->overflow = saved_overflow;
    }
}

void approval_look_show(posting_view_buf *buf, const approval_words_post *post, const approval_look_sheet *sheet) {
    const text_look_ask ask = {.text = sheet->text};
    if (approval_words_show_top(buf, post, sheet->text) && sheet->room != NULL) {
        if (sheet->is_apart) text_look_find(&ask, sheet->room);
        else look_say_hint(buf, post, sheet->text, sheet->room);
    }
    approval_words_show_rest(buf, post, sheet->all_quiet);
}
