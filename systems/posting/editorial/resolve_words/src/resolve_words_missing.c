#include "systems/posting/editorial/resolve_words/resolve_words.h"

static void resolve_words_put_missing_way(posting_view_buf *buf, uint8_t is_begun) {
    posting_view_buf_cstr(buf, "If it is really gone, call withdraw");
    if (is_begun != 0u) {
        posting_view_buf_cstr(buf, ".");
        return;
    }
    posting_view_buf_cstr(buf, ", then edit, approve and schedule: it goes out as a new post.");
}

void resolve_words_missing_online(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "Noted, on the word of person ");
    posting_view_buf_u64(buf, item->person);
    posting_view_buf_cstr(buf, ": the message is online. "
                               "Simple has changed nothing on the channel. "
                               "If a later look does not find the message either, the alert comes back.");
    if (item->next == RESOLVE_WORDS_NEXT_APPROVE) {
        posting_view_buf_cstr(buf, " The new text can be approved again.");
    } else if (item->next == RESOLVE_WORDS_NEXT_EDIT) {
        posting_view_buf_cstr(buf, " The new text needs edit and approve.");
    }
}

void resolve_words_missing_look(posting_view_buf *buf, const resolve_words_case *item) {
    resolve_words_look(buf, item);
    posting_view_buf_cstr(buf, " If it is there, call resolve with outcome \"online\". ");
    resolve_words_put_missing_way(buf, item->is_begun);
}

void resolve_words_missing_refuse(posting_view_buf *buf, const resolve_words_case *item) {
    posting_view_buf_cstr(buf, "Nothing changed: Simple already takes this message for gone. ");
    resolve_words_put_missing_way(buf, item->is_begun);
}

void resolve_words_old_gone(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "Noted, on your word: the old post is no longer online. Simple has not looked. The new post stays online.");
}

void resolve_words_missing_closed(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "Nothing changed: the service itself says that it has no such post, "
                               "and Simple has closed it. If you see the message on the channel all "
                               "the same, delete it there by hand before a new post goes out.");
}

bool resolve_words_missing_say(posting_view_buf *buf, const resolve_words_case *item, bool is_closed, bool is_look) {
    if (is_closed) {
        resolve_words_missing_closed(buf);
        return false;
    }
    if (is_look) {
        resolve_words_missing_look(buf, item);
        return true;
    }
    resolve_words_missing_refuse(buf, item);
    return false;
}
