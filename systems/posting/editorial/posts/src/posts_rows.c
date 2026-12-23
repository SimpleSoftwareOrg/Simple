#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"
#include "systems/posting/foreign/posting_foreign.h"

static bool posts_event_set_ok(const calendar_event_set *event) {
    if (posts_is_zero(event->event_id, CALENDAR_ID_BYTES) || event->end_utc < event->start_utc) return false;
    if (event->brand < 1u || event->brand > CALENDAR_BRANDS_MAX || event->status > CALENDAR_STATUS_MAX) return false;
    if (event->kind > CALENDAR_KIND_MAX || event->flags > CALENDAR_FLAGS_MAX) return false;
    return posts_is_zero(event->reserved, sizeof event->reserved);
}

static bool posts_apply_event_set(posts_state *state, const ev_head *head, const calendar_event_set *event) {
    posting_event_fact fact = posts_event_fact(head, event->event_id, POSTING_EVENT_CORE);
    size_t slot;
    if (!posts_event_set_ok(event)) return false;
    fact.end_utc = event->end_utc;
    if (!posting_event_times_is_news(&state->times, &fact)) return true;
    if (!posting_event_times_take(&state->times, &fact)) return false;
    slot = posts_find_event_images(state, event->event_id);
    if (slot < POSTS_EVENTS_CAP) state->events[slot].event_end_s = posts_known_end(event->end_utc);
    return true;
}

static void posts_apply_event_removed(posts_state *state, const ev_head *head, const calendar_drop_event *event) {
    posting_event_fact fact = posts_event_fact(head, event->event_id, POSTING_EVENT_REMOVED);
    size_t slot = posts_find_event_images(state, event->event_id);
    if (!posting_event_times_take(&state->times, &fact) || slot >= POSTS_EVENTS_CAP) return;
    if (!posting_event_times_holds(&state->times, event->event_id, POSTING_EVENT_IMAGES)) {
        posts_clear_row(state, &state->events[slot]);
        return;
    }
    if (posting_event_times_holds(&state->times, event->event_id, POSTING_EVENT_CORE)) return;
    state->events[slot].event_end_s = 0;
}

void posts_posts_on_event_removed(posts_state *state, const ev_head *head, const calendar_drop_event *event) {
    if (state == NULL || head == NULL || event == NULL) return;
    posts_apply_event_removed(state, head, event);
}

void posts_posts_on_tick(posts_state *state, const ev_head *head, const clock_tick *event) {
    (void)event;
    if (state != NULL && head != NULL) posting_event_times_tick(&state->times, head->time_us);
}

void posts_posts_on_event_set(posts_state *state, const ev_head *head, const calendar_event_set *event) {
    if (state == NULL || head == NULL || event == NULL) return;
    if (!posts_apply_event_set(state, head, event) && state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

static bool posts_fold_event_set(posts_state *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    if (head->len != sizeof event) return false;
    memcpy(&event, payload, sizeof event);
    return posts_apply_event_set(state, head, &event);
}

static bool posts_fold_event_removed(posts_state *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    if (head->len != sizeof event) return false;
    memcpy(&event, payload, sizeof event);
    posts_apply_event_removed(state, head, &event);
    return true;
}

bool posts_fold_calendar(posts_state *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET) return posts_fold_event_images(state, head, payload);
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_SET) return posts_fold_event_set(state, head, payload);
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_REMOVED) return posts_fold_event_removed(state, head, payload);
    return false;
}
