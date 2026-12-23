#include "systems/posting/editorial/resolve_words/resolve_words.h"

static void put_resolve(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "call resolve with pub_id=");
    posting_view_buf_hex(buf, item->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome ");
}

void resolve_words_match_first(posting_view_buf *buf, const char *lead, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, lead);
    posting_view_buf_cstr(buf, "a look found a message that may be this post, and Simple does not know whether it is ours. Call resolve with pub_id=");
    posting_view_buf_hex(buf, pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "; it says how to check. Then answer \"online\" if it is ours, or \"not_online\" if it is not ours or not online.");
}

void resolve_words_ask_match(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "The channel's answer was lost, and a look found message ");
    posting_view_buf_plain(buf, item->number.ptr, item->number.len);
    posting_view_buf_cstr(buf, ". Simple does not know whether it is this post, so it neither changes nor deletes it, and it sends nothing again. ");
    resolve_words_look(buf, item);
    if (item->is_withdrawn != 0) {
        posting_view_buf_cstr(buf, " This post was withdrawn: if that message is this post, delete it there by hand; if it is not, leave it alone. Then ");
        put_resolve(buf, item);
        posting_view_buf_cstr(buf, "\"not_online\".");
        return;
    }
    posting_view_buf_cstr(buf, item->is_behind != 0 ? " If it is this post, correct it there by hand (also the date and time,"
                                                        " if the channel shows them) and " : " If it is this post, ");
    put_resolve(buf, item);
    posting_view_buf_cstr(buf, "\"online\". If it is not, leave it alone and answer \"not_online\". If it is this post and shall not stay online,"
                               " delete it there by hand and answer \"not_online\".");
}

static const char *way_after(const resolve_words_case *item) {
    if (item->is_withdrawn != 0) return "";
    if (item->is_begun != 0) return " The event has begun, so nothing more has to be done.";
    if (item->next == RESOLVE_WORDS_NEXT_NONE && item->is_newer != 0) return " To post the new text, call schedule: it goes out as a new post.";
    if (item->next == RESOLVE_WORDS_NEXT_APPROVE) return " To post the new text, approve and schedule it: it goes out as a new post.";
    if (item->next == RESOLVE_WORDS_NEXT_EDIT) return " To post it, edit, approve and schedule it: it goes out as a new post.";
    return " To post it after all, call withdraw, then edit, approve and schedule it: it goes out as a new post.";
}

void resolve_words_no_match(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "Noted, on your word: this post is not online. Simple leaves message ");
    posting_view_buf_plain(buf, item->number.ptr, item->number.len);
    posting_view_buf_cstr(buf, " alone and says nothing more about it. Nothing is sent now.");
    posting_view_buf_cstr(buf, way_after(item));
}
