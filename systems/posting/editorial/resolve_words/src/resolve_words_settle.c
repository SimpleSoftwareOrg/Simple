#include "systems/posting/editorial/resolve_words/src/resolve_words_internal.h"

void resolve_words_settle(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking) {
    if (is_looking) {
        posting_view_buf_cstr(buf, " Simple is still looking whether it is online, which can take half an hour; `alerts` names it when"
                                   " a person is needed, and it then names resolve.");
        return;
    }
    posting_view_buf_cstr(buf, " Settle that first: call resolve with pub_id=");
    posting_view_buf_hex(buf, pub_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "; it says how to check.");
}

void resolve_words_blocked(posting_view_buf *buf, const char *lead, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking) {
    posting_view_buf_cstr(buf, lead);
    posting_view_buf_cstr(buf, "this post may already be online, because the channel gave no clear answer.");
    resolve_words_settle(buf, pub_id, is_looking);
}

void resolve_words_change_lost(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking) {
    posting_view_buf_cstr(buf, "Not changed: the last change of this post may already be online, because the channel's answer was lost.");
    resolve_words_settle(buf, pub_id, is_looking);
}
