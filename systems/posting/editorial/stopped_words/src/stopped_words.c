#include "systems/posting/editorial/stopped_words/stopped_words.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

static void put_withdraw(posting_view_buf *buf, const stopped_words_case *item) {
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, "withdraw");
    posting_view_buf_part(buf, POSTING_PART_OTHER, " post_id=");
    posting_view_buf_hex(buf, item->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
}

static const char *late_words(change_held_why why) {
    if (change_held_for_a_key(why)) return " late, so it does not go out any more: withdraw it, or schedule it for a new time";
    if (why == CHANGE_HELD_PAUSED || why == CHANGE_HELD_QUEUED) {
        return " late, so it does not go out any more: withdraw it, or schedule it for a new time after the pause";
    }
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
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, "none");
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, "nothing: Simple sends the ");
    posting_view_buf_cstr(buf, item->is_change ? "new text" : "post");
    posting_view_buf_cstr(buf, " by itself after the pause");
    put_unless_late(buf, item);
}

static void put_after_key(posting_view_buf *buf, const stopped_words_case *item) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "none");
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, item->why == CHANGE_HELD_KEY_LOCKED ? "unlock the key store: then Simple sends the "
                                                                   : "nothing, or look whether the key store runs: Simple sends the ");
    posting_view_buf_cstr(buf, item->is_change ? "new text" : "post");
    posting_view_buf_cstr(buf, item->why == CHANGE_HELD_KEY_LOCKED ? " by itself" : " by itself when it answers");
    put_unless_late(buf, item);
}

static void put_queued(posting_view_buf *buf, const stopped_words_case *item) {
    put_after_pause(buf, item);
    posting_view_buf_cstr(buf, item->is_change ? "" : " and the channel is still on");
    posting_view_buf_cstr(buf, "; to stop it, withdraw it");
}

static void put_key_step(posting_view_buf *buf, const stopped_words_case *item) {
    if (posting_view_buf_put_read_step(buf)) return;
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, "show");
    posting_view_buf_part(buf, POSTING_PART_CHANNEL, " channel=");
    posting_view_buf_u64(buf, item->channel);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, "put the key for this channel in place on the server: then ");
    posting_view_buf_cstr(buf, item->is_for_a_person ? "`alerts` says what a person has to do" : "it goes out by itself");
    if (!item->is_for_a_person) put_unless_late(buf, item);
}

static void put_own_key_step(posting_view_buf *buf, const stopped_words_case *item) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "none");
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", item->key_step);
    posting_view_buf_cstr(buf, item->stays_off ? posting_halt_next_words(POSTING_HALT_NEXT_STAYS_OFF) : "");
    posting_view_buf_cstr(buf, item->stays_off ? ". Then " : ": then ");
    if (item->is_for_a_person) {
        posting_view_buf_cstr(buf, "`alerts` says what a person has to do");
        return;
    }
    posting_view_buf_cstr(buf, item->is_change ? "Simple sends the new text" : "Simple sends the post");
    posting_view_buf_cstr(buf, item->stays_off ? "" : " by itself");
    put_unless_late(buf, item);
}

static void put_channel_step(posting_view_buf *buf, const stopped_words_case *item) {
    const bool is_disabled = item->why == CHANGE_HELD_DISABLED;
    if (item->key_step != NULL && item->why == CHANGE_HELD_STOPPED) {
        put_own_key_step(buf, item);
        return;
    }
    if (posting_view_buf_put_read_step(buf)) return;
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, is_disabled ? "channel_set" : "switch_set");
    posting_view_buf_part(buf, POSTING_PART_CHANNEL, " channel=");
    posting_view_buf_u64(buf, item->channel);
    if (!is_disabled) return;
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, "enable the channel again, then switch it on with switch_set: then ");
    posting_view_buf_cstr(buf, item->is_for_a_person ? "`alerts` says what a person has to do" : "it goes out by itself");
    if (!item->is_for_a_person) put_unless_late(buf, item);
}

static void put_by_hand(posting_view_buf *buf, const stopped_words_case *item) {
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, "show");
    posting_view_buf_part(buf, POSTING_PART_OTHER, " post_id=");
    posting_view_buf_hex(buf, item->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, "this approved correction has to be made by hand in the channel: make it there; `alerts` names the step that ends it "
                               "when the channel runs again");
}

static void put_quiet(posting_view_buf *buf, const stopped_words_case *item) {
    put_withdraw(buf, item);
    posting_view_buf_cstr(buf, "today became a quiet day, so it does not go out unless that is taken back: withdraw it");
    posting_view_buf_cstr(buf, item->is_always_quiet ? "; every day left before the event is a quiet day"
                                                     : "; to post it on another day, then call edit, approve and schedule");
}

static void put_handed_over(posting_view_buf *buf) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "none");
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=",
                               "leave the channel as it is: it was set to be worked by hand before this text left, so this text"
                               " does not go out any more; alerts says soon what to do");
}

static void put_goes_no_more(posting_view_buf *buf, const stopped_words_case *item) {
    if (item->goes_no_more == STOPPED_WORDS_HANDED_OVER) {
        put_handed_over(buf);
        return;
    }
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, "show");
    posting_view_buf_part(buf, POSTING_PART_OTHER, " post_id=");
    posting_view_buf_hex(buf, item->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, "leave the channel as it is: this text does not go out any more; `show` says why and what to do");
}

void stopped_words_put_step(posting_view_buf *buf, const stopped_words_case *item) {
    if (item->is_change && item->is_for_a_person) {
        put_by_hand(buf, item);
        return;
    }
    if (put_too_late(buf, item)) return;
    if (item->is_quiet) {
        put_quiet(buf, item);
        return;
    }
    if (item->goes_no_more != 0u) {
        put_goes_no_more(buf, item);
        return;
    }
    if (item->why == CHANGE_HELD_QUEUED) put_queued(buf, item);
    else if (item->why == CHANGE_HELD_PAUSED) put_after_pause(buf, item);
    else if (change_held_for_a_key(item->why)) put_after_key(buf, item);
    else if (item->why == CHANGE_HELD_NO_KEY) put_key_step(buf, item);
    else put_channel_step(buf, item);
}
