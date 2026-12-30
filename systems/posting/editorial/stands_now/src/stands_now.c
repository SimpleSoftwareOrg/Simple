#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static const char STANDS_TOO_LONG[] =
    "nothing goes out: the text is longer than this channel takes now; call `withdraw`, then `edit` with a shorter text, then `approve`";
static const char STANDS_CHANGE_TOO_LONG[] =
    "nothing changes online: the new text is longer than this channel takes now; call `edit` with a shorter text, then `approve`";
static const char STANDS_NOT_ALLOWED[] =
    "nothing goes out: the club's rules do not allow a word or a price in this text now; call `withdraw`, "
    "then `edit` with another text, then `approve`";
static const char STANDS_CHANGE_NOT_ALLOWED[] =
    "nothing changes online: the club's rules do not allow a word or a price in the new text now; call `edit` with another text, then `approve`";
static const char STANDS_THEN_SCHEDULE[] = " and `schedule`";
static const char STANDS_THEN_NO_DAY[] = "; every day left before the event is a quiet day";
static const char STANDS_QUIET[] =
    "nothing goes out: its day became a quiet day after its time was set, so it does not go out on that day";
static const char STANDS_HANDED[] =
    "nothing goes out: this channel was set to be worked by hand before it left, `alerts` says in a moment what to do";
static const char STANDS_OPEN_PACK[] =
    "nothing goes out: this channel was set to be worked by hand before it left, and an older text still waits in its pack; "
    "call `manual_skip` for it if nobody posted it, `manual_posted` only if it is online";
static const char STANDS_HANDED_STALE_CHANGE[] =
    "nothing goes out: this channel was set to be worked by hand before it left, and this text is out of date; call `edit`, then `approve`";
static const char STANDS_HANDED_STALE_OTHER[] =
    "nothing goes out: this channel was set to be worked by hand before it left, and its yes does not hold any more";
static const char STANDS_PAUSE_LATER[] =
    "it goes out later than planned: this channel asked for a pause until ";
static const char STANDS_PAUSE_LATE[] =
    "nothing goes out for it: this channel asked for a pause until ";
static const char STANDS_PAUSE_TAIL[] = ", and that is too late for this post";
static const char STANDS_KEY_UNKNOWN[] = "it is not known whether the key is there";

const char *stands_now_key_unknown_words(void) {
    return STANDS_KEY_UNKNOWN;
}

static uint8_t stands_now_kind_of(goes_out_say say) {
    if (say == GOES_OUT_SAY_NOT) return POSTING_WHEN_PROMISE_NOT;
    return say == GOES_OUT_SAY_GOES ? POSTING_WHEN_PROMISE_GOES : POSTING_WHEN_PROMISE_PLANNED;
}

posting_when_promise stands_now_to_promise(const stands_now_answer *answer) {
    posting_when_promise promise = {.kind = POSTING_WHEN_PROMISE_PLANNED};
    if (answer == NULL || answer->promise == GOES_OUT_SAY_UNCHECKED) return promise;
    promise.leaves = answer->moment;
    promise.words = answer->words;
    promise.kind = stands_now_kind_of(answer->promise);
    promise.is_later = answer->why == GOES_OUT_LATER ? 1u : 0u;
    return promise;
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

static void stands_now_put_handed(posting_view_buf *buf, const goes_out_facts *facts, const goes_out_plan *plan) {
    bool is_change = false;
    if (posting_out_has_open_pack(facts->content, plan->post_id)) {
        posting_view_buf_cstr(buf, STANDS_OPEN_PACK);
        return;
    }
    if (!goes_out_approval_is_stale(facts, plan, &is_change)) {
        posting_view_buf_cstr(buf, STANDS_HANDED);
        return;
    }
    posting_view_buf_cstr(buf, is_change ? STANDS_HANDED_STALE_CHANGE : STANDS_HANDED_STALE_OTHER);
}

static void stands_now_put_new_text(posting_view_buf *buf, const goes_out_plan *plan, const char *words) {
    posting_view_buf_cstr(buf, words);
    posting_view_buf_cstr(buf, plan->all_quiet != 0u ? STANDS_THEN_NO_DAY : STANDS_THEN_SCHEDULE);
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
        stands_now_put_new_text(buf, plan, STANDS_TOO_LONG);
    } else if (why == GOES_OUT_NOT_ALLOWED) {
        stands_now_put_new_text(buf, plan, STANDS_NOT_ALLOWED);
    } else if (why == GOES_OUT_QUIET_DAY) {
        posting_view_buf_cstr(buf, STANDS_QUIET);
    } else if (why == GOES_OUT_HANDED_OVER) {
        stands_now_put_handed(buf, facts, plan);
    }
}

static bool stands_now_is_pause(goes_out_why why) {
    return why == GOES_OUT_LATER || why == GOES_OUT_PAUSED;
}

static bool stands_now_can_say(const goes_out_facts *facts, const goes_out_plan *plan,
                               goes_out_why why, bool for_schedule) {
    if (why == GOES_OUT_NO_YES) return false;
    if (stands_now_waits_bit(why) != APPROVAL_WORDS_WAITS_NOT) {
        return for_schedule || plan->due_utc != 0 || plan->is_quiet != 0u;
    }
    if (stands_now_is_pause(why)) return facts->held.alerts != NULL;
    return true;
}

static void stands_now_put_planned(posting_view_buf *buf, const stands_now_ask *ask,
                                   const stands_now_answer *answer) {
    if (answer->why == GOES_OUT_LATER) {
        stands_now_put_pause(buf, ask->facts->content, answer->moment_utc, true);
        if (ask->for_schedule) posting_view_buf_cstr(buf, "; ");
    }
    if (ask->for_schedule) posting_view_buf_cstr(buf, STANDS_KEY_UNKNOWN);
}

static goes_out_why stands_now_why_of_change(const goes_out_facts *facts, const stands_now_ask *ask,
                                             const stands_now_answer *answer) {
    const goes_out_why open = goes_out_when_open(facts, ask->plan);
    if (stands_now_waits_bit(answer->why) == APPROVAL_WORDS_WAITS_NOT || open == GOES_OUT_BY_ITSELF) return answer->why;
    return open == GOES_OUT_NO_YES && ask->is_new_yes ? answer->why : open;
}

static void stands_now_put_held_change(posting_view_buf *buf, goes_out_why why) {
    const uint8_t bit = stands_now_waits_bit(why);
    if (bit != APPROVAL_WORDS_WAITS_NOT) {
        approval_words_put_change_waits(buf, bit);
    } else if (why == GOES_OUT_TOO_LONG) {
        posting_view_buf_cstr(buf, STANDS_CHANGE_TOO_LONG);
    } else if (why == GOES_OUT_NOT_ALLOWED) {
        posting_view_buf_cstr(buf, STANDS_CHANGE_NOT_ALLOWED);
    }
}

static void stands_now_put_change_not(posting_view_buf *buf, const goes_out_facts *facts,
                                      const stands_now_ask *ask, const stands_now_answer *answer) {
    const goes_out_why why = stands_now_why_of_change(facts, ask, answer);
    int64_t end_utc = 0;
    if (why == GOES_OUT_NO_YES && ask->is_new_yes && facts->held.alerts != NULL) end_utc = goes_out_pause_end(facts, ask->plan);
    if (end_utc != 0) {
        stands_now_put_pause(buf, facts->content, end_utc, true);
        return;
    }
    stands_now_put_held_change(buf, why);
}

static void stands_now_put_not(posting_view_buf *buf, const goes_out_facts *facts,
                               const stands_now_ask *ask, const stands_now_answer *answer) {
    const uint8_t bit = stands_now_waits_bit(answer->why);
    if (!stands_now_can_say(facts, ask->plan, answer->why, ask->for_schedule)) return;
    if (bit != APPROVAL_WORDS_WAITS_NOT && ask->for_schedule) {
        approval_words_put_waits_for(buf, bit, NULL);
        return;
    }
    if (answer->why == GOES_OUT_PAUSED) {
        int64_t end_utc = goes_out_pause_end(facts, ask->plan);
        if (end_utc != 0) stands_now_put_pause(buf, facts->content, end_utc, false);
        return;
    }
    stands_now_put_body(buf, facts, ask->plan, answer->why);
}

static void stands_now_put_answer(posting_view_buf *buf, const goes_out_facts *facts,
                                  const stands_now_ask *ask, const stands_now_answer *answer) {
    if (ask->is_change && answer->promise == GOES_OUT_SAY_NOT) {
        stands_now_put_change_not(buf, facts, ask, answer);
    } else if (answer->promise == GOES_OUT_SAY_NOT) {
        stands_now_put_not(buf, facts, ask, answer);
    } else if (answer->promise == GOES_OUT_SAY_PLANNED) {
        stands_now_put_planned(buf, ask, answer);
    } else if (answer->why == GOES_OUT_LATER && facts->held.alerts != NULL && answer->moment_utc != 0) {
        stands_now_put_pause(buf, facts->content, answer->moment_utc, true);
    }
}

static int64_t stands_now_moment_utc(const goes_out_facts *facts, const goes_out_plan *plan,
                                     goes_out_say promise, goes_out_why why) {
    if (promise == GOES_OUT_SAY_NOT) return 0;
    if (why == GOES_OUT_LATER) {
        return facts->held.alerts != NULL ? goes_out_pause_end(facts, plan) : 0;
    }
    return plan->due_utc;
}

static bool stands_now_valid_ask(const goes_out_facts *facts, const goes_out_plan *plan) {
    return facts != NULL && plan != NULL && facts->content != NULL && plan->post_id != NULL;
}

static bool stands_now_edits_live(const stands_now_ask *ask) {
    posting_content_approval found;
    return posting_content_approval_of(ask->facts->content, ask->plan->post_id, &found) && found.edits_live != 0u;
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

static bool stands_now_may_write(const stands_now_ask *ask) {
    const posting_content_post *post;
    if (ask == NULL || !stands_now_valid_ask(ask->facts, ask->plan)) return false;
    if (!ask->for_schedule && goes_out_is_handed_over(ask->facts, ask->plan)) return true;
    if (ask->is_change) return stands_now_edits_live(ask);
    post = stands_now_target_post(ask->facts->content, ask->plan->post_id, ask->for_schedule);
    if (post == NULL) return false;
    return ask->allow_own_pub || !stands_now_own_pub_exists(ask->facts->content, post);
}

static void stands_now_decide(const goes_out_facts *facts, const goes_out_plan *plan,
                              stands_now_answer *out) {
    out->why = goes_out_as_things_stand(facts, plan);
    out->promise = goes_out_promise(facts, plan);
    out->moment_utc = stands_now_moment_utc(facts, plan, out->promise, out->why);
    if (out->moment_utc > 0) out->moment = stands_now_moment_of(facts->content, out->moment_utc);
}

static void stands_now_finish(posting_view_buf *buf, stands_now_answer *out, size_t mark) {
    if (buf->overflow) {
        buf->used = mark;
        out->overflow = true;
        return;
    }
    if (buf->used > mark) out->words = (core_str_t){buf->data + mark, buf->used - mark};
}

__attribute__((noinline)) static size_t stands_now_decide_and_put(posting_view_buf *buf, const stands_now_ask *ask,
                                                         stands_now_answer *out) {
    goes_out_facts local = *ask->facts;
    size_t mark;
    local.keys_gone |= goes_out_keys_gone(local.held.alerts);
    stands_now_decide(&local, ask->plan, out);
    mark = buf->used;
    stands_now_put_answer(buf, &local, ask, out);
    return mark;
}

void stands_now_read(posting_view_buf *buf, const stands_now_ask *ask, stands_now_answer *out) {
    if (out == NULL) return;
    *out = (stands_now_answer){.promise = GOES_OUT_SAY_UNCHECKED, .overflow = buf != NULL && buf->overflow};
    if (buf == NULL || buf->overflow || !stands_now_may_write(ask)) return;
    stands_now_finish(buf, out, stands_now_decide_and_put(buf, ask, out));
}

stands_now_outcome stands_now_answer_of(posting_view_buf *buf, const stands_now_ask *ask,
                                        stands_now_answer *out) {
    stands_now_read(buf, ask, out);
    if (out == NULL) return STANDS_NOW_NONE;
    if (out->overflow) return STANDS_NOW_NO_ROOM;
    return out->words.len > 0u ? STANDS_NOW_WRITTEN : STANDS_NOW_NONE;
}

bool stands_now_promise_of(posting_view_buf *buf, const stands_now_ask *ask,
                           posting_when_promise *out) {
    stands_now_answer answer;
    if (out == NULL) return false;
    *out = (posting_when_promise){0};
    if (stands_now_answer_of(buf, ask, &answer) == STANDS_NOW_NO_ROOM) return false;
    *out = stands_now_to_promise(&answer);
    return true;
}

bool stands_now_put_older_pack(posting_view_buf *buf, const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (!posting_out_has_open_pack(content, post_id)) return false;
    posting_view_buf_cstr(buf, "; as things stand, ");
    posting_view_buf_cstr(buf, STANDS_OPEN_PACK);
    return true;
}

static bool stands_now_fits_wrap(size_t mark, size_t total, size_t cap) {
    return mark <= cap && total <= cap - mark;
}

static bool stands_now_wrap_total(size_t prefix_len, size_t body_len, size_t end_len, size_t *out) {
    if (prefix_len > SIZE_MAX - body_len) return false;
    if (prefix_len + body_len > SIZE_MAX - end_len) return false;
    *out = prefix_len + body_len + end_len;
    return true;
}

static stands_now_outcome stands_now_wrap_format(posting_view_buf *buf, const stands_now_format *format,
                                                 const stands_now_answer *answer, size_t mark) {
    const size_t prefix_len = format->prefix != NULL ? strlen(format->prefix) : 0u;
    const size_t end_len = format->end != NULL ? strlen(format->end) : 0u;
    const size_t body_len = answer->words.len;
    size_t total = 0u;
    if (!stands_now_wrap_total(prefix_len, body_len, end_len, &total) ||
        !stands_now_fits_wrap(mark, total, buf->cap)) {
        buf->used = mark;
        buf->overflow = true;
        return STANDS_NOW_NO_ROOM;
    }
    if (prefix_len > 0u) {
        memmove(buf->data + mark + prefix_len, answer->words.ptr, body_len);
        memcpy(buf->data + mark, format->prefix, prefix_len);
    }
    if (end_len > 0u) memcpy(buf->data + mark + prefix_len + body_len, format->end, end_len);
    buf->used = mark + total;
    return buf->used > mark ? STANDS_NOW_WRITTEN : STANDS_NOW_NONE;
}

stands_now_outcome stands_now_write_with(posting_view_buf *buf, const goes_out_facts *facts,
                                         const goes_out_plan *plan, const stands_now_format *format) {
    stands_now_ask ask;
    stands_now_answer answer;
    stands_now_outcome result;
    size_t mark;
    if (buf == NULL || format == NULL) return STANDS_NOW_NONE;
    if (buf->overflow) return STANDS_NOW_NO_ROOM;
    ask = (stands_now_ask){.facts = facts, .plan = plan, .for_schedule = format->for_schedule,
                           .is_change = format->is_change, .is_new_yes = format->is_new_yes};
    mark = buf->used;
    result = stands_now_answer_of(buf, &ask, &answer);
    if (result != STANDS_NOW_WRITTEN) return result;
    return stands_now_wrap_format(buf, format, &answer, mark);
}

stands_now_outcome stands_now_write(posting_view_buf *buf, const goes_out_facts *facts,
                                    const goes_out_plan *plan, bool for_schedule) {
    const stands_now_format format = {.prefix = "", .end = "", .for_schedule = for_schedule};
    return stands_now_write_with(buf, facts, plan, &format);
}

stands_now_outcome stands_now_put(posting_view_buf *buf, const goes_out_facts *facts,
                                  const goes_out_plan *plan, bool is_where) {
    const stands_now_format format = {.prefix = is_where ? " as_things_stand=" : "as things stand: ",
                                      .end = is_where ? "" : "\n"};
    return stands_now_write_with(buf, facts, plan, &format);
}

stands_now_outcome stands_now_put_change(posting_view_buf *buf, const goes_out_facts *facts,
                                         const goes_out_plan *plan, stands_now_place place) {
    const stands_now_format format = {.prefix = place == STANDS_NOW_WHERE ? " as_things_stand="
                                                : place == STANDS_NOW_SHOW ? "as things stand: " : "; as things stand, ",
                                      .end = place == STANDS_NOW_SHOW ? "\n" : "", .is_change = true,
                                      .is_new_yes = place == STANDS_NOW_APPROVED};
    return stands_now_write_with(buf, facts, plan, &format);
}
