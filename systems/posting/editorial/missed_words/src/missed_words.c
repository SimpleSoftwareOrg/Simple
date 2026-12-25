#include "systems/posting/editorial/missed_words/missed_words.h"

#include <stddef.h>

#include "systems/posting/shared/posting_phase/posting_phase.h"

static const char *cause_text(uint8_t cause) {
    if (cause == MISSED_WORDS_SERVER_DOWN) return "the server was not running; ";
    if (cause == MISSED_WORDS_CHANNEL_OFF) return "the channel was switched off; ";
    if (cause == MISSED_WORDS_CHANNEL_STOPPED) return "the channel had stopped after a failure; ";
    return "";
}

void missed_words_why(posting_view_buf *buf, uint8_t cause, uint32_t limit_s) {
    if (cause == MISSED_WORDS_BEGUN) {
        posting_view_buf_cstr(buf, "the event has already begun");
        return;
    }
    if (cause == MISSED_WORDS_BY_HAND) {
        posting_view_buf_cstr(buf, "its time came while the channel was worked by hand");
        return;
    }
    posting_view_buf_cstr(buf, cause_text(cause));
    posting_view_buf_cstr(buf, "it was more than ");
    posting_view_buf_length(buf, limit_s);
    posting_view_buf_cstr(buf, " late");
}

static void put_count(posting_view_buf *buf, const char *label, uint64_t count) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_u64(buf, count);
}

void missed_words_not_sent(posting_view_buf *buf, const missed_words_old *old) {
    put_count(buf, "alert kind=posts_not_sent channel=", old->channel);
    put_count(buf, " severity=info count=", old->count);
    put_count(buf, " reason=", old->count);
    posting_view_buf_cstr(buf, old->count == 1u ? " approved post was" : " approved posts were");
    posting_view_buf_cstr(buf, " not sent, because the channel was switched off at the planned time");
    if (old->ahead == 0) {
        posting_view_buf_cstr(buf, " action=none do=nothing, the events have begun or are over\n");
        return;
    }
    put_count(buf, " action=waiting do=look at waiting, ", old->ahead);
    posting_view_buf_cstr(buf, " can still be scheduled again\n");
}

void missed_words_too_late(posting_view_buf *buf, const missed_words_held *held) {
    put_count(buf, "alert kind=posts_held channel=", held->channel);
    put_count(buf, " severity=info count=", held->count);
    put_count(buf, " reason=", held->count);
    posting_view_buf_cstr(buf, held->count == 1u ? " approved post is" : " approved posts are");
    posting_view_buf_cstr(buf, " too late to go out by now, because the channel is ");
    posting_view_buf_cstr(buf, held->is_disabled ? "disabled" : "switched off");
    posting_view_buf_cstr(buf, " action=waiting do=look at waiting and withdraw what is no longer wanted");
    if (held->ahead != 0) {
        put_count(buf, "; ", held->ahead);
        posting_view_buf_cstr(buf, " can still go out: let the channel run again and then schedule it for a new time");
    }
    posting_view_buf_cstr(buf, "\n");
}

const char *missed_words_over(uint8_t phase) {
    if (phase == POSTING_PHASE_OVER) return "the event is over, nothing to do";
    if (phase == POSTING_PHASE_BEGUN) return "the event has begun, nothing to do";
    return NULL;
}

const char *missed_words_unclear(bool looks) {
    return looks ? "nothing yet: Simple is still looking whether the post is online" : "look whether this post is online and call resolve";
}
