#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"
#include "systems/posting/foreign/posting_foreign.h"

enum { POSTS_MICROS_PER_SECOND = 1000000 };

int64_t posts_fold_time_utc(const ev_head *head) {
    int64_t seconds = head->time_us / POSTS_MICROS_PER_SECOND;
    return head->time_us % POSTS_MICROS_PER_SECOND < 0 ? seconds - 1 : seconds;
}

size_t posts_find_event_images(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (size_t idx = 0; idx < POSTS_EVENTS_CAP; idx++) {
        if (state->events[idx].used != 0 &&
            memcmp(state->events[idx].event_id, event_id, EDITORIAL_ID_BYTES) == 0) {
            return idx;
        }
    }
    return POSTS_EVENTS_CAP;
}

void posts_refresh_event_hashes(posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        if (state->entries[idx].state == 0) continue;
        if (memcmp(state->entries[idx].event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        (void)posts_entry_hash(state, idx, state->entries[idx].content_hash);
    }
}

static uint32_t posts_known_end(int64_t end_utc) {
    uint32_t seconds = 0;
    if (end_utc < 1) return 1u;
    if (end_utc > UINT32_MAX) return UINT32_MAX;
    memcpy(&seconds, &end_utc, sizeof seconds);
    return seconds;
}

static bool posts_event_set_ok(const calendar_event_set *event) {
    if (posts_is_zero(event->event_id, CALENDAR_ID_BYTES) || event->end_utc < event->start_utc) return false;
    if (event->brand < 1u || event->brand > CALENDAR_BRANDS_MAX || event->status > CALENDAR_STATUS_MAX) return false;
    if (event->kind > CALENDAR_KIND_MAX || event->flags > CALENDAR_FLAGS_MAX) return false;
    return posts_is_zero(event->reserved, sizeof event->reserved);
}

static bool posts_apply_event_set(posts_state *state, const ev_head *head, const calendar_event_set *event) {
    posts_row_wanted wanted = {.event_id = event->event_id, .now_utc = posts_fold_time_utc(head)};
    posts_event_images *row;
    if (!posts_event_set_ok(event)) return false;
    wanted.has_ended = event->end_utc < wanted.now_utc;
    row = posts_row_for_event(state, &wanted);
    if (row == NULL) return wanted.has_ended;
    row->event_end_s = posts_known_end(event->end_utc);
    return true;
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

bool posts_fold_calendar(posts_state *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET) return posts_fold_event_images(state, head, payload);
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_SET) return posts_fold_event_set(state, head, payload);
    return false;
}
