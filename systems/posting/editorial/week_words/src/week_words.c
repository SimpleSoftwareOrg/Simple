#include <string.h>

#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/week_words/week_words.h"

enum { WEEK_LINES_CHANGES = 8 };

static void week_put_time(posting_view_buf *buf, const week_watch_state *week, int64_t utc) {
    posting_when_moment moment = {.utc = utc};
    post_local_date local;
    if (posting_zone_local_date(&week->zone, utc, &local)) {
        moment = (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day,
                                       .hour = local.hour, .minute = local.minute, .weekday = local.weekday,
                                       .is_local = 1u};
    }
    posting_when_put_time(buf, &moment);
}

static void week_put_name(posting_view_buf *buf, const week_watch_event *event) {
    if (event->name_len == 0) posting_view_buf_cstr(buf, "an event");
    else posting_view_buf_plain(buf, event->name, event->name_len);
}

static void week_put_moved(posting_view_buf *buf, const week_watch_state *week, const week_watch_change *change) {
    const bool only_end = change->before->start_utc == change->after->start_utc;
    posting_view_buf_cstr(buf, only_end ? ": ended " : ": was ");
    week_put_time(buf, week, only_end ? change->before->end_utc : change->before->start_utc);
    posting_view_buf_cstr(buf, only_end ? ", now ends " : ", now ");
    week_put_time(buf, week, only_end ? change->after->end_utc : change->after->start_utc);
    if (change->before->name_len == change->after->name_len &&
        memcmp(change->before->name, change->after->name, change->after->name_len) == 0) return;
    posting_view_buf_cstr(buf, ", and now called ");
    week_put_name(buf, change->after);
}

static void week_put_dated(posting_view_buf *buf, const week_watch_state *week, const week_watch_change *change) {
    static const char *const before[] = {
        [WEEK_WATCH_CALLED_OFF] = ": was ", [WEEK_WATCH_REMOVED] = ": was ", [WEEK_WATCH_NEW] = ": new on ",
        [WEEK_WATCH_CALLED_ON] = ": on again, ", [WEEK_WATCH_UNWATCHED] = ": on "};
    static const char *const after[] = {
        [WEEK_WATCH_CALLED_OFF] = ", now cancelled", [WEEK_WATCH_REMOVED] = ", now removed",
        [WEEK_WATCH_NEW] = "", [WEEK_WATCH_CALLED_ON] = "",
        [WEEK_WATCH_UNWATCHED] = ", not watched any more: look at it in the calendar"};
    const week_watch_event *event = change->before != NULL ? change->before : change->after;
    posting_view_buf_cstr(buf, before[change->kind]);
    week_put_time(buf, week, event->start_utc);
    posting_view_buf_cstr(buf, after[change->kind]);
}

static void week_put_change(posting_view_buf *buf, const week_watch_state *week, const week_watch_change *change) {
    if (change->kind == WEEK_WATCH_NOT_PUBLIC) {
        posting_view_buf_cstr(buf, "an event on ");
        week_put_time(buf, week, change->before->start_utc);
        posting_view_buf_cstr(buf, " is no longer public");
        return;
    }
    week_put_name(buf, change->before != NULL ? change->before : change->after);
    if (change->kind == WEEK_WATCH_MOVED) {
        week_put_moved(buf, week, change);
    } else if (change->kind == WEEK_WATCH_RENAMED) {
        posting_view_buf_cstr(buf, ": now called ");
        week_put_name(buf, change->after);
    } else {
        week_put_dated(buf, week, change);
    }
}

static void week_put_brand(posting_view_buf *buf, const week_watch_post *post, const week_watch_change *change) {
    const week_watch_event *event = change->after != NULL ? change->after : change->before;
    if (event->brand == post->brand) return;
    posting_view_buf_cstr(buf, " (brand ");
    posting_view_buf_u64(buf, event->brand);
    posting_view_buf_cstr(buf, ")");
}

void week_words_put_left_out(posting_view_buf *buf, const week_watch_state *week) {
    uint8_t first[EDITORIAL_ID_BYTES] = {0};
    uint32_t count = week == NULL ? 0u : week_watch_left_out_count(week, first);
    posting_view_buf_cstr(buf, "events are not watched for ");
    posting_view_buf_u64(buf, count);
    posting_view_buf_cstr(buf, " hand-written post(s), this one among them: 32 others are watched already");
}

static bool week_put_changes(posting_view_buf *buf, const week_watch_state *week, const week_watch_since *since,
                             const char *lead) {
    static week_watch_change changes[WEEK_LINES_CHANGES];
    uint32_t count = week_watch_changes(week, since, changes, WEEK_LINES_CHANGES);
    for (uint32_t index = 0; index < count && index < WEEK_LINES_CHANGES; index++) {
        posting_view_buf_cstr(buf, index == 0 ? lead : "; ");
        week_put_change(buf, week, &changes[index]);
        week_put_brand(buf, since->post, &changes[index]);
    }
    if (count > WEEK_LINES_CHANGES) posting_view_buf_cstr(buf, "; and more");
    return count > 0;
}

bool week_words_put(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask) {
    const week_watch_post *post;
    if (week == NULL) return false;
    if (week_watch_is_left_out(week, ask->post_id)) {
        posting_view_buf_cstr(buf, ask->lead);
        posting_view_buf_cstr(buf, "events of these days are not watched for this post: 32 hand-written posts are watched");
        return true;
    }
    post = week_watch_find(week, ask->post_id);
    if (post == NULL) return false;
    const week_watch_since since = {.post = post, .mark = week_watch_sheet_mark(post), .now_utc = ask->now_utc};
    return week_put_changes(buf, week, &since, ask->lead);
}
