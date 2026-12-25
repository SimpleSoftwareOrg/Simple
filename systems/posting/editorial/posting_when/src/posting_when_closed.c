#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

static const char *withdrawn_words(uint8_t reason) {
    if (reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED) {
        return "Not planned: the event was cancelled, so this post was withdrawn.";
    }
    if (reason == EDITORIAL_WITHDRAW_EVENT_REMOVED) {
        return "Not planned: the event is no longer in the calendar, so this post was withdrawn.";
    }
    return "Not planned: this post was withdrawn. To use it again, call edit, then approve, then schedule.";
}

static const char *state_words(uint8_t state, uint8_t reason) {
    if (state == EDITORIAL_POST_DRAFT) {
        return "Not planned: this post is not approved yet. Call show, then approve with its content_hash, then schedule.";
    }
    if (state == EDITORIAL_POST_STALE_STATE) {
        return "Not planned: the event or the channel changed after this post was written. Call edit, then approve, then"
               " schedule.";
    }
    if (state == EDITORIAL_POST_REJECTED_STATE) {
        return "Not planned: this post was rejected. To use it again, call edit, then approve, then schedule.";
    }
    if (state == EDITORIAL_POST_WITHDRAWN_STATE) return withdrawn_words(reason);
    return "Not planned: the text or the pictures are not the ones that were approved. Withdraw this post, call edit, then"
           " approve, then schedule.";
}

void posting_when_say_state(posting_view_buf *buf, uint8_t state, uint8_t reason) {
    posting_view_buf_cstr(buf, state_words(state, reason));
}

static void closed_put_online(posting_view_buf *buf, const posting_when_moment *live) {
    posting_view_buf_cstr(buf, "Not planned: this post is online with this text");
    if (live->is_local != 0) {
        posting_view_buf_cstr(buf, " since ");
        posting_when_put_time(buf, live);
    }
    posting_view_buf_cstr(buf, ", and a second one is not sent. To correct it call edit; to take it down call withdraw; for another post call compose.");
}

void posting_when_say_closed(posting_view_buf *buf, uint8_t way, const posting_when_moment *due) {
    if (way == POSTING_WHEN_CLOSED_SENT) {
        posting_view_buf_cstr(buf, "Nothing changed: this post was already handed over for sending on ");
        posting_when_put_time(buf, due);
        posting_view_buf_cstr(buf, ". Call show to see how it went.");
        return;
    }
    if (way == POSTING_WHEN_CLOSED_ONLINE) {
        closed_put_online(buf, due);
        return;
    }
    posting_view_buf_cstr(buf, "Not planned: the schedule does not take this post. Nothing was changed.");
}

bool posting_when_say_late(posting_view_buf *buf, const posting_when_answer *answer, uint32_t limit_s) {
    if (!posting_missed_is_late(answer->due.utc, answer->now_utc, limit_s)) return false;
    posting_view_buf_cstr(buf, "Not planned: ");
    if (answer->due.is_local != 0) posting_when_put_time(buf, &answer->due);
    else posting_view_buf_cstr(buf, "that time");
    posting_view_buf_cstr(buf, " passed more than ");
    posting_view_buf_length(buf, limit_s);
    posting_view_buf_cstr(buf, " ago, and a post that late is not sent.");
    return true;
}

bool posting_when_too_late(posting_view_buf *buf, const posting_when_answer *answer, uint32_t limit_s) {
    if (!posting_when_say_late(buf, answer, limit_s)) return false;
    posting_view_buf_cstr(buf, " Call schedule with at \"now\" or with a later time.");
    return true;
}
