#include <string.h>

#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/unnamed_days/unnamed_days.h"
#include "systems/posting/editorial/week_words/week_words.h"

enum { WEEK_LINES_CHANGES = 8 };

static const char WEEK_NIGHT_UNNAMED[] = "an event";
static const char WEEK_NIGHT_ON[] = " on ";
static const char WEEK_NIGHT_HIDDEN[] = " that is not published in the calendar";
static const char WEEK_NIGHT_CANCELLED[] = " (cancelled)";
static const char WEEK_NIGHT_REMOVED[] = "an event that is no longer in the calendar";
static const char WEEK_NIGHT_NO_ROOM[] = "an event that has no room here (the 128 nearest are followed)";

_Static_assert(WEEK_WATCH_EVENTS == 128, "the words give the places of the watch");
_Static_assert(WEEK_WATCH_NAME_MAX + sizeof WEEK_NIGHT_ON + POSTING_WHEN_TIME_BYTES + sizeof WEEK_NIGHT_CANCELLED <= WEEK_WORDS_NIGHT_BYTES &&
                   sizeof WEEK_NIGHT_UNNAMED + sizeof WEEK_NIGHT_ON + POSTING_WHEN_TIME_BYTES + sizeof WEEK_NIGHT_HIDDEN <= WEEK_WORDS_NIGHT_BYTES &&
                   sizeof WEEK_NIGHT_REMOVED <= WEEK_WORDS_NIGHT_BYTES && sizeof WEEK_NIGHT_NO_ROOM <= WEEK_WORDS_NIGHT_BYTES,
               "the longest words for one night fit the room that the header promises");
_Static_assert(sizeof WEEK_NIGHT_UNNAMED <= WEEK_WATCH_NAME_MAX, "the words for a night without a name are no longer than a name");

static posting_when_moment week_moment(const week_watch_state *week, int64_t utc) {
    post_local_date local;
    if (!posting_zone_local_date(&week->zone, utc, &local)) return (posting_when_moment){.utc = utc};
    return (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day, .hour = local.hour,
                                 .minute = local.minute, .weekday = local.weekday, .is_local = 1u};
}

static void week_put_time(posting_view_buf *buf, const week_watch_state *week, int64_t utc) {
    const posting_when_moment moment = week_moment(week, utc);
    posting_when_put_time(buf, &moment);
}

static int64_t week_day(const week_watch_state *week, int64_t utc) {
    return posting_zone_floor_div(utc + posting_zone_offset_s(&week->zone, utc), POSTING_ZONE_SECONDS_PER_DAY);
}

enum { WEEK_NOON_AT_S = POSTING_ZONE_SECONDS_PER_DAY / 2 };

static int64_t week_noon(const week_watch_state *week, int64_t day) {
    const int64_t noon = day * POSTING_ZONE_SECONDS_PER_DAY + WEEK_NOON_AT_S;
    return noon - posting_zone_offset_s(&week->zone, noon);
}

static void week_put_name(posting_view_buf *buf, const week_watch_event *event) {
    if (event->name_len == 0) posting_view_buf_cstr(buf, WEEK_NIGHT_UNNAMED);
    else posting_view_buf_plain(buf, event->name, event->name_len);
}

static const week_watch_event *week_event_of(const week_watch_state *week, const uint8_t *event_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &week->events[index];
        if (event->has_core != 0 && memcmp(event->event_id, event_id, sizeof event->event_id) == 0) return event;
    }
    return NULL;
}

static const week_watch_event *week_public_before(const week_watch_state *week, const uint8_t *post_id, const uint8_t *event_id) {
    const week_watch_post *post = week_watch_find(week, post_id);
    const week_watch_mark *mark = post == NULL ? NULL : week_watch_sheet_mark(post);
    for (uint32_t index = 0; mark != NULL && index < mark->count; index++) {
        if (memcmp(mark->seen[index].event_id, event_id, sizeof mark->seen[index].event_id) == 0) return &mark->seen[index];
    }
    return NULL;
}

static void week_put_hidden(posting_view_buf *buf, const week_watch_state *week, const week_watch_event *before) {
    posting_view_buf_cstr(buf, WEEK_NIGHT_UNNAMED);
    if (before != NULL) {
        posting_view_buf_cstr(buf, WEEK_NIGHT_ON);
        week_put_time(buf, week, before->start_utc);
    }
    posting_view_buf_cstr(buf, WEEK_NIGHT_HIDDEN);
}

void week_words_put_night(posting_view_buf *buf, const week_watch_state *week, const uint8_t *post_id, const uint8_t *event_id) {
    const week_watch_event *event = week_event_of(week, event_id);
    if (event == NULL) {
        posting_view_buf_cstr(buf, posting_event_times_removed(&week->times, event_id) ? WEEK_NIGHT_REMOVED : WEEK_NIGHT_NO_ROOM);
        return;
    }
    if (event->status < WEEK_WATCH_PUBLISHED || event->status > WEEK_WATCH_CANCELLED) {
        week_put_hidden(buf, week, week_public_before(week, post_id, event_id));
        return;
    }
    week_put_name(buf, event);
    posting_view_buf_cstr(buf, WEEK_NIGHT_ON);
    week_put_time(buf, week, event->start_utc);
    if (event->status == WEEK_WATCH_CANCELLED) posting_view_buf_cstr(buf, WEEK_NIGHT_CANCELLED);
}

static void week_put_named(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask) {
    const post_nights_row *row = post_nights_find(&week->names, ask->post_id);
    const char *lead = "and also ";
    for (uint32_t index = 0; row != NULL && index < row->count; index++) {
        if (row->end_utc[index] < ask->now_utc) continue;
        posting_view_buf_cstr(buf, lead);
        week_words_put_night(buf, week, ask->post_id, row->event_ids[index]);
        posting_view_buf_cstr(buf, ", ");
        lead = "";
    }
}

static void week_ask_days(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask) {
    const post_nights_row *row = post_nights_find(&week->names, ask->post_id);
    const unnamed_days_ask days = {.week = week, .event_ids = row == NULL ? NULL : row->event_ids[0], .count = row == NULL ? 0u : row->count,
                                   .text = ask->text, .start_utc = ask->start_utc, .now_utc = ask->now_utc, .lead = " "};
    unnamed_days_put(buf, &days);
}

static void week_put_days(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask) {
    const int64_t last_day = week_day(week, ask->start_utc) + WEEK_WATCH_DAYS - 1;
    const posting_when_moment first = week_moment(week, ask->start_utc);
    const posting_when_moment last = week_moment(week, week_noon(week, last_day));
    posting_view_buf_cstr(buf, "Simple follows the events from ");
    posting_when_put_day(buf, &first);
    posting_view_buf_cstr(buf, " to ");
    posting_when_put_day(buf, &last);
    posting_view_buf_cstr(buf, " for this post, ");
    week_put_named(buf, week, ask);
    posting_view_buf_cstr(buf, "no others.");
    week_ask_days(buf, week, ask);
    if (ask->due_utc == 0 || week_day(week, ask->due_utc) <= last_day) return;
    posting_view_buf_cstr(buf, " It is planned for after these days: read its text again before it goes.");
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
    posting_view_buf_cstr(buf, " hand-written post(s), this one among them: 32 others are watched already."
                               " A change still holds such a post, but its name is not said");
}

typedef struct week_words_dst {
    posting_view_buf *buf;
    const char *lead;
    bool *wrote;
} week_words_dst;

static void week_write_changes(week_words_dst dst, const week_watch_state *week, const week_watch_since *since) {
    week_watch_change changes[WEEK_LINES_CHANGES];
    uint32_t count = week_watch_changes(week, since, changes, WEEK_LINES_CHANGES);
    for (uint32_t index = 0; index < count && index < WEEK_LINES_CHANGES; index++) {
        posting_view_buf_cstr(dst.buf, index == 0 ? dst.lead : "; ");
        week_put_change(dst.buf, week, &changes[index]);
        week_put_brand(dst.buf, since->post, &changes[index]);
    }
    if (count > WEEK_LINES_CHANGES) posting_view_buf_cstr(dst.buf, "; and more");
    if (count > 0 && dst.wrote != NULL) *dst.wrote = true;
}

static void week_write_known(week_words_dst dst, const week_watch_state *week, const week_words_ask *ask) {
    const week_watch_post *post = week_watch_find(week, ask->post_id);
    const week_watch_since since = {.post = post, .mark = post == NULL ? NULL : week_watch_sheet_mark(post), .now_utc = ask->now_utc};
    if (post != NULL) {
        week_write_changes(dst, week, &since);
        return;
    }
    if (!week_watch_is_left_out(week, ask->post_id)) return;
    posting_view_buf_cstr(dst.buf, dst.lead);
    posting_view_buf_cstr(dst.buf, "not known by name, because 32 other hand-written posts are watched");
    if (dst.wrote != NULL) *dst.wrote = true;
}

static void week_words_into(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask, bool *wrote) {
    week_words_dst dst = {.buf = buf, .wrote = wrote};
    bool has_days;
    if (wrote != NULL) *wrote = false;
    if (week == NULL) return;
    has_days = ask->start_utc != 0;
    if (has_days) {
        posting_view_buf_cstr(buf, ask->lead);
        week_put_days(buf, week, ask);
        if (wrote != NULL) *wrote = true;
    }
    dst.lead = has_days ? " Changed since this text was written or approved: " : ask->lead;
    week_write_known(dst, week, ask);
}

bool week_words_put(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask) {
    bool wrote = false;
    week_words_into(buf, week, ask, &wrote);
    return wrote;
}

void week_words_write(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask) {
    week_words_into(buf, week, ask, NULL);
}
