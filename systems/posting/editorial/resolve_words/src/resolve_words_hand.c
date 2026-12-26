#include "systems/posting/editorial/resolve_words/src/resolve_words_internal.h"

const char *resolve_words_why_refused(const resolve_words_case *item) {
    if (item->is_typed != 0) {
        return "Simple has changed nothing, because the number of this message was typed by hand: the old text is still online, unless the"
               " message is gone, on ";
    }
    if (item->is_by_hand != 0) {
        return "Simple has changed nothing, because this channel is worked by hand: the old text is still online, unless the message is gone, on ";
    }
    return "The channel refused to change this message, so the old text is still online, unless the message is gone, on ";
}

void resolve_words_ask_unsent(posting_view_buf *buf, const resolve_words_case *item) {
    static const char OLD_FIRST[] = "Simple did not send this post, because an older message of it is online or could be. Do not post it by hand beside"
                                    " that one: do first what `alerts` and `waiting` say about it.";
    if (item->is_old_out != 0) {
        posting_view_buf_cstr(buf, OLD_FIRST);
        return;
    }
    posting_view_buf_cstr(buf, "Simple did not send this post, and this channel is worked by hand now. Open ");
    posting_when_put_channel(buf, &item->place);
    posting_view_buf_cstr(buf, " and post it there by hand; it is ");
    resolve_words_put_text(buf, item);
    sent_words_put_event(buf, item->event, ", for ");
    posting_view_buf_cstr(buf, "; show has the whole text and the pictures. Then call resolve with pub_id=");
    posting_view_buf_hex(buf, item->pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " and outcome \"online\", with its message number or url if you have it; or call withdraw if nobody shall"
                               " post it.");
}
