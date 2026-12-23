#include "systems/posting/editorial/live_words/live_words.h"

void live_words_found(posting_view_buf *buf, const live_words_match *item) {
    posting_view_buf_cstr(buf, "a look found a message that may be this post; Simple does not know whether it is its own post,"
                               " so it neither changes nor deletes it");
    if (item->is_new_held != 0) posting_view_buf_cstr(buf, ", and the new text was not sent");
    else if (item->is_changed != 0 && item->is_withdrawn == 0) posting_view_buf_cstr(buf, "; this post has changed since");
    posting_view_buf_cstr(buf, " message=");
    posting_view_buf_plain(buf, item->number.ptr, item->number.len);
    if (item->text.len == 0u) return;
    posting_view_buf_cstr(buf, " begins=\"");
    posting_view_buf_plain(buf, item->text.ptr, item->text.len);
    posting_view_buf_cstr(buf, item->is_cut != 0 ? "...\"" : "\"");
}

void live_words_found_do(posting_view_buf *buf, const live_words_match *item) {
    posting_view_buf_cstr(buf, "look whether message ");
    posting_view_buf_plain(buf, item->number.ptr, item->number.len);
    if (item->is_withdrawn != 0) {
        posting_view_buf_cstr(buf, " is this post: it was withdrawn, so if the message is this post, delete it there by hand; if it is not, leave it alone."
                                   " Then call resolve with outcome \"not_online\"");
        return;
    }
    posting_view_buf_cstr(buf, item->is_changed != 0 ? " is this post: if it is, correct it there by hand (also the date and time, if the channel"
                                                       " shows them), because this post has changed since, and call resolve with outcome \"online\""
                                                     : " is this post: if it is, call resolve with outcome \"online\"");
    posting_view_buf_cstr(buf, "; if it is not, leave it alone and call resolve with outcome \"not_online\"; if it is this post and shall not stay"
                               " online, delete it there by hand and call resolve with outcome \"not_online\"");
}
