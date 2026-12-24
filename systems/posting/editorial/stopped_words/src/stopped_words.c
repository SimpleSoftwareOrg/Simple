#include "systems/posting/editorial/stopped_words/stopped_words.h"

static void put_withdraw(posting_view_buf *buf, const stopped_words_case *item) {
    posting_view_buf_id(buf, " action=withdraw post_id=", item->post_id);
    posting_view_buf_cstr(buf, " do=");
}

static const char *late_words(change_held_why why) {
    if (why == CHANGE_HELD_QUEUED) return " late, but it still goes out when the bot takes calls again: to stop it, withdraw it";
    if (why == CHANGE_HELD_PAUSED) return " late, so it does not go out any more: withdraw it, or schedule it for a new time after the pause";
    return " late, so it does not go out any more: withdraw it, or let the channel run again and then schedule it for a new time";
}

static bool put_too_late(posting_view_buf *buf, const stopped_words_case *item) {
    if (item->has_begun) {
        put_withdraw(buf, item);
        posting_view_buf_cstr(buf, "the event has begun, so it does not go out any more: withdraw it");
        return true;
    }
    if (!item->is_late) return false;
    put_withdraw(buf, item);
    posting_view_buf_cstr(buf, "it is more than ");
    posting_view_buf_length(buf, item->limit_s);
    posting_view_buf_cstr(buf, late_words(item->why));
    return true;
}

static void put_unless_late(posting_view_buf *buf, const stopped_words_case *item) {
    if (item->is_change) return;
    posting_view_buf_cstr(buf, ", if it is not more than ");
    posting_view_buf_length(buf, item->limit_s);
    posting_view_buf_cstr(buf, " late by then");
}

static void put_after_pause(posting_view_buf *buf, const stopped_words_case *item) {
    posting_view_buf_cstr(buf, " action=none do=nothing: Simple sends the ");
    posting_view_buf_cstr(buf, item->is_change ? "new text" : "post");
    posting_view_buf_cstr(buf, " by itself after the pause");
    put_unless_late(buf, item);
}

static void put_channel_step(posting_view_buf *buf, const stopped_words_case *item) {
    const bool is_disabled = item->why == CHANGE_HELD_DISABLED;
    posting_view_buf_cstr(buf, is_disabled ? " action=channel_set channel=" : " action=switch_set channel=");
    posting_view_buf_u64(buf, item->channel);
    if (!is_disabled) return;
    posting_view_buf_cstr(buf, " do=enable the channel again: then it goes out by itself");
    put_unless_late(buf, item);
}

void stopped_words_put_step(posting_view_buf *buf, const stopped_words_case *item) {
    static const char QUEUED[] = " action=none do=nothing: Simple sends the post by itself after the pause, even if the channel is disabled or "
                                 "switched off by then; to stop it, withdraw it";
    if (put_too_late(buf, item)) return;
    if (item->why == CHANGE_HELD_QUEUED) posting_view_buf_cstr(buf, QUEUED);
    else if (item->why == CHANGE_HELD_PAUSED) put_after_pause(buf, item);
    else put_channel_step(buf, item);
}
