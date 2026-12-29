#include <string.h>

#include "systems/posting/editorial/week_watch/src/week_watch_internal.h"

typedef struct week_watch_list {
    week_watch_change *out;
    uint32_t cap;
    uint32_t count;
} week_watch_list;

static void week_watch_note(week_watch_list *list, week_watch_change change) {
    if (list->count < list->cap) list->out[list->count] = change;
    list->count += 1u;
}

static bool week_watch_same_name(const week_watch_event *before, const week_watch_event *after) {
    return before->name_len == after->name_len && memcmp(before->name, after->name, before->name_len) == 0;
}

static week_watch_kind week_watch_compare(const week_watch_event *before, const week_watch_event *after) {
    if (!week_watch_public(after)) return WEEK_WATCH_NOT_PUBLIC;
    if (after->status == WEEK_WATCH_CANCELLED && before->status != WEEK_WATCH_CANCELLED) return WEEK_WATCH_CALLED_OFF;
    if (before->status == WEEK_WATCH_CANCELLED && after->status != WEEK_WATCH_CANCELLED) return WEEK_WATCH_CALLED_ON;
    if (before->start_utc != after->start_utc || before->end_utc != after->end_utc) return WEEK_WATCH_MOVED;
    return week_watch_same_name(before, after) ? WEEK_WATCH_SAME : WEEK_WATCH_RENAMED;
}

static bool week_watch_over(const week_watch_event *before, const week_watch_event *after, int64_t now_utc) {
    return before->end_utc < now_utc && (after == NULL || after->end_utc < now_utc);
}

static bool week_watch_tells(const week_watch_state *state, const week_watch_since *since, const week_watch_change *change) {
    if (!week_watch_over(change->before, change->after, since->now_utc)) return true;
    if (since->mark == &since->post->online || !week_watch_is_named(state, since->post->post_id, change->before->event_id)) return false;
    return change->kind == WEEK_WATCH_REMOVED || change->kind == WEEK_WATCH_NOT_PUBLIC || change->kind == WEEK_WATCH_CALLED_OFF;
}

static void week_watch_old_events(const week_watch_state *state, const week_watch_since *since, week_watch_list *list) {
    const week_watch_mark *mark = since->mark;
    for (uint32_t index = 0; index < mark->count; index++) {
        const week_watch_event *before = &mark->seen[index];
        const week_watch_event *after = week_watch_current(state, before->event_id);
        week_watch_change change = {.before = before, .after = after, .kind = WEEK_WATCH_UNWATCHED};
        if (week_watch_was_removed(state, before->event_id)) change.kind = WEEK_WATCH_REMOVED;
        if (after != NULL && after->has_core != 0) change.kind = week_watch_compare(before, after);
        if (change.kind != WEEK_WATCH_SAME && week_watch_tells(state, since, &change)) week_watch_note(list, change);
    }
}

static bool week_watch_seen_before(const week_watch_mark *mark, const uint8_t *event_id) {
    for (uint32_t index = 0; index < mark->count; index++) {
        if (week_watch_same_id(mark->seen[index].event_id, event_id)) return true;
    }
    return false;
}

static bool week_watch_is_new(const week_watch_state *state, const week_watch_post *post,
                              const week_watch_event *event, int64_t now_utc) {
    if (event->has_core == 0 || event->start_utc <= now_utc) return false;
    if (event->status != WEEK_WATCH_PUBLISHED) return false;
    return week_watch_is_named(state, post->post_id, event->event_id) || week_watch_in_week(state, post->start_utc, event->start_utc);
}

uint32_t week_watch_changes(const week_watch_state *state, const week_watch_since *since, week_watch_change *out,
                            uint32_t cap) {
    week_watch_list list = {.out = out, .cap = cap};
    const week_watch_post *post = since->post;
    const week_watch_mark *mark = since->mark;
    const int64_t now_utc = since->now_utc;
    if (mark == NULL || mark->set == 0) return 0;
    week_watch_old_events(state, since, &list);
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &state->events[index];
        if (mark->cut != 0 && !week_watch_is_named(state, post->post_id, event->event_id)) continue;
        if (!week_watch_is_new(state, post, event, now_utc) || week_watch_seen_before(mark, event->event_id)) continue;
        week_watch_note(&list, (week_watch_change){.after = event, .kind = WEEK_WATCH_NEW});
    }
    return list.count;
}
