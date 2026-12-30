#include <string.h>

#include "systems/posting/editorial/week_watch/src/week_watch_internal.h"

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

static bool week_watch_old_event(const week_watch_walk *walk, uint32_t place, week_watch_change *change) {
    const week_watch_event *before = &walk->since->mark->seen[place];
    const week_watch_event *after = week_watch_current(walk->state, before->event_id);
    *change = (week_watch_change){.before = before, .after = after, .kind = WEEK_WATCH_UNWATCHED};
    if (week_watch_was_removed(walk->state, before->event_id)) change->kind = WEEK_WATCH_REMOVED;
    if (after != NULL && after->has_core != 0) change->kind = week_watch_compare(before, after);
    return change->kind != WEEK_WATCH_SAME && week_watch_tells(walk->state, walk->since, change);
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

static bool week_watch_new_event(const week_watch_walk *walk, uint32_t place, week_watch_change *change) {
    const week_watch_state *state = walk->state;
    const week_watch_post *post = walk->since->post;
    const week_watch_mark *mark = walk->since->mark;
    const week_watch_event *event = &state->events[place];
    if (mark->cut != 0 && !week_watch_is_named(state, post->post_id, event->event_id)) return false;
    if (!week_watch_is_new(state, post, event, walk->since->now_utc) || week_watch_seen_before(mark, event->event_id)) return false;
    *change = (week_watch_change){.after = event, .kind = WEEK_WATCH_NEW};
    return true;
}

bool week_watch_next(week_watch_walk *walk, week_watch_change *change) {
    const week_watch_mark *mark = walk->since->mark;
    if (mark == NULL || mark->set == 0) return false;
    while (walk->place < mark->count + WEEK_WATCH_EVENTS) {
        const uint32_t place = walk->place++;
        if (place < mark->count ? week_watch_old_event(walk, place, change) : week_watch_new_event(walk, place - mark->count, change)) return true;
    }
    return false;
}

uint32_t week_watch_changes(const week_watch_state *state, const week_watch_since *since, week_watch_change *out,
                            uint32_t cap) {
    week_watch_walk walk = {.state = state, .since = since};
    week_watch_change change;
    uint32_t count = 0;
    while (week_watch_next(&walk, &change)) {
        if (count < cap) out[count] = change;
        count += 1u;
    }
    return count;
}
