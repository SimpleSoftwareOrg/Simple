#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static const char STANDS_TOO_LONG[] =
    "nothing goes out: the text is longer than this channel takes now; call `edit`, then `approve` and `schedule`";
static const char STANDS_QUIET[] =
    "nothing goes out: its day became a quiet day after its time was set, so it does not go out on that day";
static const char STANDS_PAUSE_LATER[] =
    "it goes out later than planned: this channel asked for a pause until ";
static const char STANDS_PAUSE_LATE[] =
    "nothing goes out for it: this channel asked for a pause until ";
static const char STANDS_PAUSE_TAIL[] = ", and that is too late for this post";

uint32_t stands_now_keys_gone(void) {
    return 0u;
}

static bool own_pub_exists(const posting_content_state *content, const posting_content_post *post) {
    for (uint32_t slot = 0u; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_content_pub *pub = &content->pubs[slot];
        if (pub->used == 0u || pub->revision != post->revision || pub->channel != post->channel) continue;
        if (memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static posting_when_moment moment_of(const posting_content_state *content, int64_t utc) {
    posting_zone_setting zone;
    post_local_date local;
    if (content == NULL || content->has_zone == 0u) return (posting_when_moment){.utc = utc};
    memcpy(&zone, &content->zone, sizeof zone);
    if (!posting_zone_valid(&zone) || !posting_zone_local_date(&zone, utc, &local)) {
        return (posting_when_moment){.utc = utc};
    }
    return (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day,
                                 .hour = local.hour, .minute = local.minute, .weekday = local.weekday,
                                 .is_local = 1u};
}

static uint8_t waits_bit_of(goes_out_why why) {
    switch (why) {
    case GOES_OUT_DISABLED: return APPROVAL_WORDS_WAITS_CHANNEL;
    case GOES_OUT_OFF: return APPROVAL_WORDS_WAITS_SWITCH;
    case GOES_OUT_STOPPED: return APPROVAL_WORDS_WAITS_STOPPED;
    case GOES_OUT_NO_PLACE: return APPROVAL_WORDS_WAITS_PLACE;
    case GOES_OUT_OLD_ONLINE: return APPROVAL_WORDS_WAITS_OLD;
    case GOES_OUT_NO_KEY: return APPROVAL_WORDS_WAITS_KEY;
    default: return APPROVAL_WORDS_WAITS_NOT;
    }
}

static bool put_pause(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan, bool is_late) {
    const int64_t end_utc = goes_out_pause_end(facts, plan);
    posting_when_moment moment;
    if (end_utc == 0) return false;
    moment = moment_of(facts->content, end_utc);
    posting_view_buf_cstr(buf, is_late ? STANDS_PAUSE_LATER : STANDS_PAUSE_LATE);
    posting_when_put_time(buf, &moment);
    if (!is_late) posting_view_buf_cstr(buf, STANDS_PAUSE_TAIL);
    return true;
}

static bool put_other_why(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan,
                          goes_out_why why) {
    if (why == GOES_OUT_BY_HAND || why == GOES_OUT_AT_THE_DESK) {
        posting_view_buf_cstr(buf, approval_words_by_person());
        return true;
    }
    if (why == GOES_OUT_TOO_LONG) { posting_view_buf_cstr(buf, STANDS_TOO_LONG); return true; }
    if (why == GOES_OUT_QUIET_DAY) { posting_view_buf_cstr(buf, STANDS_QUIET); return true; }
    if (why == GOES_OUT_LATER) return put_pause(buf, facts, plan, true);
    if (why == GOES_OUT_PAUSED) return put_pause(buf, facts, plan, false);
    return false;
}

static bool put_waits_why(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan,
                          goes_out_why why) {
    const uint8_t bit = waits_bit_of(why);
    posting_when_moment moment;
    if (bit == APPROVAL_WORDS_WAITS_NOT) return false;
    if (plan->due_utc == 0 && plan->is_quiet == 0u) return false;
    moment = moment_of(facts->content, plan->due_utc);
    approval_words_put_waits_for(buf, bit, &moment);
    return true;
}

static bool skipped_for_schedule(goes_out_why why) {
    return why == GOES_OUT_BY_HAND || why == GOES_OUT_NO_PLACE || why == GOES_OUT_QUIET_DAY;
}

static bool put_why(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan,
                    bool for_schedule) {
    const goes_out_why why = goes_out_as_things_stand(facts, plan);
    const uint8_t bit = waits_bit_of(why);
    if (for_schedule && skipped_for_schedule(why)) return false;
    if (bit != APPROVAL_WORDS_WAITS_NOT && for_schedule) {
        approval_words_put_waits_for(buf, bit, NULL);
        return true;
    }
    if (bit != APPROVAL_WORDS_WAITS_NOT) return put_waits_why(buf, facts, plan, why);
    return put_other_why(buf, facts, plan, why);
}

static bool is_valid_ask(const posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan) {
    return buf != NULL && !buf->overflow && facts != NULL && plan != NULL &&
           facts->content != NULL && plan->post_id != NULL;
}

bool stands_now_write(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan,
                      bool for_schedule) {
    size_t mark;
    uint32_t slot;
    const posting_content_post *post;
    if (!is_valid_ask(buf, facts, plan)) return false;
    slot = posting_book_find_post(facts->content->posts, plan->post_id);
    if (slot >= POSTING_CONTENT_POSTS_CAP) return false;
    post = &facts->content->posts[slot];
    if (!for_schedule && post->state != POSTING_BOOK_POST_SCHEDULED) return false;
    if (own_pub_exists(facts->content, post)) return false;
    mark = buf->used;
    if (!put_why(buf, facts, plan, for_schedule) || buf->overflow || buf->used == mark) {
        buf->used = mark;
        buf->overflow = false;
        return false;
    }
    return true;
}

static bool can_put_why(const goes_out_facts *facts, const goes_out_plan *plan, bool for_schedule) {
    const goes_out_why why = goes_out_as_things_stand(facts, plan);
    if (why == GOES_OUT_BY_ITSELF || why == GOES_OUT_NO_YES) return false;
    if (for_schedule && skipped_for_schedule(why)) return false;
    if (waits_bit_of(why) != APPROVAL_WORDS_WAITS_NOT && !for_schedule && plan->due_utc == 0) return false;
    if ((why == GOES_OUT_LATER || why == GOES_OUT_PAUSED) && goes_out_pause_end(facts, plan) == 0) return false;
    return true;
}

static bool is_ready_post(const goes_out_facts *facts, const goes_out_plan *plan, bool for_schedule) {
    const uint32_t slot = posting_book_find_post(facts->content->posts, plan->post_id);
    const posting_content_post *post;
    if (slot >= POSTING_CONTENT_POSTS_CAP) return false;
    post = &facts->content->posts[slot];
    if (!for_schedule && post->state != POSTING_BOOK_POST_SCHEDULED) return false;
    return !own_pub_exists(facts->content, post) && can_put_why(facts, plan, for_schedule);
}

void stands_now_put(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan, bool is_where) {
    goes_out_facts local;
    size_t mark;
    if (!is_valid_ask(buf, facts, plan)) return;
    local = *facts;
    local.keys_gone = stands_now_keys_gone();
    if (!is_ready_post(&local, plan, false)) return;
    mark = buf->used;
    posting_view_buf_cstr(buf, is_where ? " as_things_stand=" : "as things stand: ");
    if (!stands_now_write(buf, &local, plan, false)) {
        buf->used = mark;
        buf->overflow = false;
        return;
    }
    if (!is_where) posting_lines_put_row_end(buf);
    if (buf->overflow) {
        buf->used = mark;
        buf->overflow = false;
    }
}

void stands_now_put_schedule(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan) {
    goes_out_facts local;
    size_t mark;
    if (!is_valid_ask(buf, facts, plan)) return;
    local = *facts;
    local.keys_gone = stands_now_keys_gone();
    if (!is_ready_post(&local, plan, true)) return;
    mark = buf->used;
    posting_view_buf_cstr(buf, mark > 0u ? " As things stand, " : "As things stand, ");
    if (!stands_now_write(buf, &local, plan, true) || buf->overflow) {
        buf->used = mark;
        buf->overflow = false;
    }
}
