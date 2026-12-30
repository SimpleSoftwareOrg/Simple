#include <string.h>

#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/shared/posting_book/posting_book.h"

void posting_page_fill_text_line(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, POSTING_PAGE_SHAPE_LINE);
    rows_text(builder, POSTING_PAGE_KEY_TEXT, *text);
}

void posting_page_put_held_back(posting_view_buf *buf, const approval_words_post *post) {
    if (post->next.typed.len == 0u && held_words_refuse(buf, post->content, post->post_id, "Nothing goes out for now: ")) {
        posting_view_buf_raw(buf, "\n", 1u);
    }
}

bool posting_page_old_post_stays(const approval_words_post *post) {
    const posting_book_answer answer = posting_content_out_of_post(post->content, post->post_id);
    return answer.out == POSTING_BOOK_OUT_ONLINE && answer.is_unwanted == 0;
}

void posting_page_put_taken_down(posting_view_buf *buf, const approval_words_post *post) {
    const bool is_new = post->will.kind == APPROVAL_WORDS_GOES_OUT || post->will.kind == APPROVAL_WORDS_NEEDS_SCHEDULE;
    if (post->will.kind == APPROVAL_WORDS_NOT_ASKED || (post->will.takes_back & PUB_FOLLOW_TAKEN_SOON) == 0) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_ONLINE, "online: ", "the post was withdrawn and its message is being taken down.");
    if (is_new) posting_view_buf_cstr(buf, " What you approve now goes out as a new post.");
    posting_lines_put_row_end(buf);
}

bool posting_page_say_changed_setup(posting_view_buf *buf, const posting_content_state *content,
                                    const unsigned char *line, size_t len) {
    static const char refused[] = " 0 54";
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_buf words = {.data = buf->data + buf->used, .cap = buf->cap - buf->used};
    if (len != POSTING_LINES_PERIOD_ID_SIGNS + sizeof refused - 1u) return false;
    if (memcmp(line + POSTING_LINES_PERIOD_ID_SIGNS, refused, sizeof refused - 1u) != 0) return false;
    if (!posting_fields_parse_hex((core_str_t){(const char *)line, POSTING_LINES_PERIOD_ID_SIGNS}, post_id, sizeof post_id)) return false;
    posting_view_buf_plain(&words, (const char *)line, POSTING_LINES_PERIOD_ID_SIGNS);
    posting_view_buf_cstr(&words, " refused: ");
    if (!approval_words_on_its_own(&words, content, post_id)) return false;
    buf->used += words.used;
    buf->overflow = buf->overflow || words.overflow;
    return true;
}

void posting_page_put_answer_words(posting_view_buf *buf, ev_bytes tail) {
    if (tail.len == 0u || tail.bytes == NULL) return;
    posting_view_buf_plain(buf, (const char *)tail.bytes, tail.len);
    posting_view_buf_raw(buf, "\n", 1u);
}
