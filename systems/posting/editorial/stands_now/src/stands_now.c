#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static const char STANDS_TOO_LONG[] =
    "nothing goes out: the text is longer than this channel takes now; call `edit`, then `approve` and `schedule`";
static const char STANDS_QUIET[] =
    "nothing goes out: its day became a quiet day after its time was set, so it does not go out on that day";
static const char STANDS_HANDED[] =
    "nothing goes out: this channel was set to be worked by hand before it left, `alerts` says in a moment what to do";
static const char STANDS_PAUSE_LATER[] =
    "it goes out later than planned: this channel asked for a pause until ";
static const char STANDS_PAUSE_LATE[] =
    "nothing goes out for it: this channel asked for a pause until ";
static const char STANDS_PAUSE_TAIL[] = ", and that is too late for this post";

uint32_t stands_now_keys_gone(void) {
    return 0u;
}

static bool stands_now_own_pub_exists(const posting_content_state *content, const posting_content_post *post) {
    for (uint32_t slot = 0u; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_content_pub *pub = &content->pubs[slot];
        if (pub->used == 0u || pub->revision != post->revision || pub->channel != post->channel) continue;
        if (memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static posting_when_moment stands_now_moment_of(const posting_content_state *content, int64_t utc) {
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

static uint8_t stands_now_waits_bit(goes_out_why why) {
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

static void stands_now_put_pause(posting_view_buf *buf, const posting_content_state *content,
                                 int64_t end_utc, bool is_later) {
    posting_when_moment moment = stands_now_moment_of(content, end_utc);
    posting_view_buf_cstr(buf, is_later ? STANDS_PAUSE_LATER : STANDS_PAUSE_LATE);
    posting_when_put_time(buf, &moment);
    if (!is_later) posting_view_buf_cstr(buf, STANDS_PAUSE_TAIL);
}

static void stands_now_put_body(posting_view_buf *buf, const goes_out_facts *facts,
                                const goes_out_plan *plan, goes_out_why why) {
    const uint8_t bit = stands_now_waits_bit(why);
    posting_when_moment moment;
    if (bit != APPROVAL_WORDS_WAITS_NOT) {
        moment = stands_now_moment_of(facts->content, plan->due_utc);
        approval_words_put_waits_for(buf, bit, &moment);
    } else if (why == GOES_OUT_BY_HAND || why == GOES_OUT_AT_THE_DESK) {
        posting_view_buf_cstr(buf, approval_words_by_person());
    } else if (why == GOES_OUT_TOO_LONG) {
        posting_view_buf_cstr(buf, STANDS_TOO_LONG);
    } else if (why == GOES_OUT_QUIET_DAY) {
        posting_view_buf_cstr(buf, STANDS_QUIET);
    } else if (why == GOES_OUT_HANDED_OVER) {
        posting_view_buf_cstr(buf, STANDS_HANDED);
    }
}

static bool stands_now_skipped_for_schedule(goes_out_why why) {
    return why == GOES_OUT_BY_HAND || why == GOES_OUT_NO_PLACE || why == GOES_OUT_QUIET_DAY;
}

static bool stands_now_is_pause(goes_out_why why) {
    return why == GOES_OUT_LATER || why == GOES_OUT_PAUSED;
}

static bool stands_now_can_say(const goes_out_facts *facts, const goes_out_plan *plan,
                               goes_out_why why, bool for_schedule) {
    if (why == GOES_OUT_BY_ITSELF || why == GOES_OUT_NO_YES) return false;
    if (for_schedule && stands_now_skipped_for_schedule(why)) return false;
    if (stands_now_waits_bit(why) != APPROVAL_WORDS_WAITS_NOT) {
        return for_schedule || plan->due_utc != 0 || plan->is_quiet != 0u;
    }
    if (stands_now_is_pause(why)) return facts->held.alerts != NULL;
    return true;
}

typedef struct stands_now_choice {
    goes_out_why why;
    bool for_schedule;
    uint8_t reserved[3];
    int64_t end_utc;
} stands_now_choice;

static void stands_now_put_middle(posting_view_buf *buf, const goes_out_facts *facts,
                                  const goes_out_plan *plan, const stands_now_choice *choice) {
    const uint8_t bit = stands_now_waits_bit(choice->why);
    if (bit != APPROVAL_WORDS_WAITS_NOT && choice->for_schedule) {
        approval_words_put_waits_for(buf, bit, NULL);
        return;
    }
    if (stands_now_is_pause(choice->why)) {
        stands_now_put_pause(buf, facts->content, choice->end_utc, choice->why == GOES_OUT_LATER);
        return;
    }
    stands_now_put_body(buf, facts, plan, choice->why);
}

static bool stands_now_emit_all(posting_view_buf *buf, const goes_out_facts *facts,
                                const goes_out_plan *plan, const stands_now_format *format) {
    stands_now_choice choice = {.why = goes_out_as_things_stand(facts, plan),
                                .for_schedule = format->for_schedule};
    if (!stands_now_can_say(facts, plan, choice.why, format->for_schedule)) return false;
    if (stands_now_is_pause(choice.why)) {
        choice.end_utc = goes_out_pause_end(facts, plan);
        if (choice.end_utc == 0) return false;
    }
    if (format->prefix != NULL) posting_view_buf_cstr(buf, format->prefix);
    if (!buf->overflow) stands_now_put_middle(buf, facts, plan, &choice);
    if (!buf->overflow && format->end != NULL) posting_view_buf_cstr(buf, format->end);
    return true;
}

static bool stands_now_valid_ask(const goes_out_facts *facts, const goes_out_plan *plan,
                                 const stands_now_format *format) {
    return facts != NULL && plan != NULL && format != NULL &&
           facts->content != NULL && plan->post_id != NULL;
}

static const posting_content_post *stands_now_target_post(const posting_content_state *content,
                                                          const uint8_t *post_id, bool for_schedule) {
    const uint32_t slot = posting_book_find_post(content->posts, post_id);
    const posting_content_post *post;
    if (slot >= POSTING_CONTENT_POSTS_CAP) return NULL;
    post = &content->posts[slot];
    if (!for_schedule && post->state != POSTING_BOOK_POST_SCHEDULED) return NULL;
    return post;
}

static bool stands_now_may_write(const goes_out_facts *facts, const goes_out_plan *plan,
                                 const stands_now_format *format) {
    const posting_content_post *post;
    if (!stands_now_valid_ask(facts, plan, format)) return false;
    if (!format->for_schedule && posting_out_is_handed(facts->content, plan->post_id)) return true;
    post = stands_now_target_post(facts->content, plan->post_id, format->for_schedule);
    return post != NULL && !stands_now_own_pub_exists(facts->content, post);
}

stands_now_outcome stands_now_write_with(posting_view_buf *buf, const goes_out_facts *facts,
                                         const goes_out_plan *plan, const stands_now_format *format) {
    goes_out_facts local;
    size_t mark;
    if (buf == NULL) return STANDS_NOW_NONE;
    if (buf->overflow) return STANDS_NOW_NO_ROOM;
    if (!stands_now_may_write(facts, plan, format)) return STANDS_NOW_NONE;
    local = *facts;
    if (format->use_keys_gone) local.keys_gone = stands_now_keys_gone();
    mark = buf->used;
    if (!stands_now_emit_all(buf, &local, plan, format)) return STANDS_NOW_NONE;
    if (buf->overflow) {
        buf->used = mark;
        return STANDS_NOW_NO_ROOM;
    }
    return buf->used > mark ? STANDS_NOW_WRITTEN : STANDS_NOW_NONE;
}

stands_now_outcome stands_now_write(posting_view_buf *buf, const goes_out_facts *facts,
                                    const goes_out_plan *plan, bool for_schedule) {
    const stands_now_format format = {.prefix = "", .end = "", .for_schedule = for_schedule};
    return stands_now_write_with(buf, facts, plan, &format);
}

stands_now_outcome stands_now_put(posting_view_buf *buf, const goes_out_facts *facts,
                                  const goes_out_plan *plan, bool is_where) {
    const stands_now_format format = {.prefix = is_where ? " as_things_stand=" : "as things stand: ",
                                      .end = is_where ? "" : "\n",
                                      .use_keys_gone = true};
    return stands_now_write_with(buf, facts, plan, &format);
}

stands_now_outcome stands_now_put_schedule(posting_view_buf *buf, const goes_out_facts *facts,
                                           const goes_out_plan *plan) {
    const bool has_text = buf != NULL && buf->used > 0u;
    const stands_now_format format = {.prefix = has_text ? " As things stand, " : "As things stand, ",
                                      .end = "",
                                      .for_schedule = true,
                                      .use_keys_gone = true};
    return stands_now_write_with(buf, facts, plan, &format);
}
