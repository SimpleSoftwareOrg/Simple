#include "systems/posting/editorial/resolve_words/src/resolve_words_internal.h"

static const char HELD[] = "The message is still on the channel, and Simple does not delete it now: ";

static const char AFTER_PAUSE[] = ". It deletes it by itself after the pause. If that is too late, delete the message there by hand.";

static const char RUN_AGAIN[] = ": then Simple deletes it by itself, and all that waits goes out too, so look at `alerts` and `waiting` first.";

void resolve_words_put_held(posting_view_buf *buf, const resolve_words_deletion *told) {
    if (told->held_by == NULL) return;
    if (buf->used > 0) posting_view_buf_cstr(buf, " ");
    posting_view_buf_cstr(buf, HELD);
    posting_view_buf_cstr(buf, told->held_by);
    if (told->is_paused != 0) {
        posting_view_buf_cstr(buf, AFTER_PAUSE);
        return;
    }
    posting_view_buf_cstr(buf, ". Delete it there by hand, then ");
    resolve_words_put_gone_call(buf, told->gone_pub_id);
    posting_view_buf_cstr(buf, " Or let the channel run again with ");
    posting_view_buf_cstr(buf, told->is_disabled != 0 ? "`channel_set`, then `switch_set`" : "`switch_set`");
    posting_view_buf_cstr(buf, RUN_AGAIN);
}
