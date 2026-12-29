#include <string.h>

#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

static const int64_t DRAFTING_EVICT_NOW_US = (int64_t)DRAFTING_EVICT_NOW_S * 1000000;

void drafting_evict_id(uint8_t out[16], uint32_t number) {
    uint8_t bytes[4];
    memcpy(bytes, &number, sizeof bytes);
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[14] = bytes[1];
    out[15] = bytes[0];
}

static bool drafting_evict_fold(drafting_state *state, uint16_t kind, uint32_t len, const void *payload) {
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = DRAFTING_EVICT_NOW_US};
    return drafting_fold(state, &head, payload);
}

bool drafting_evict_holds(const drafting_state *state, uint32_t number) {
    uint8_t event_id[16];
    drafting_evict_id(event_id, number);
    return drafting_event_find(state, event_id) != NULL;
}

bool drafting_evict_put(drafting_state *state, uint32_t number, int64_t end_utc, int64_t time_us) {
    calendar_event_set event = {.start_utc = end_utc, .end_utc = end_utc, .brand = 1, .status = 1};
    ev_head head = {.len = sizeof event, .kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .seq = 1, .time_us = time_us};
    drafting_evict_id(event.event_id, number);
    return drafting_fold(state, &head, &event);
}

bool drafting_evict_put_now(drafting_state *state, uint32_t number, int64_t end_utc) {
    return drafting_evict_put(state, number, end_utc, DRAFTING_EVICT_NOW_US);
}

bool drafting_evict_name(drafting_state *state, uint32_t number, uint16_t text_bytes) {
    unsigned char room[sizeof(calendar_put_name) + 4];
    calendar_put_name event = {.text_bytes = text_bytes};
    drafting_evict_id(event.event_id, number);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, "Four", 4);
    return drafting_evict_fold(state, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, sizeof room, room);
}

static bool drafting_evict_approve(drafting_state *state, const uint8_t post_id[16]) {
    editorial_post_approved event = {.revision = 1, .person = 7};
    memcpy(event.post_id, post_id, 16);
    return drafting_evict_fold(state, EDITORIAL_POST_APPROVED, sizeof event, &event);
}

static bool drafting_evict_schedule(drafting_state *state, const uint8_t post_id[16]) {
    editorial_post_scheduled event = {.revision = 1, .channel = 1};
    memcpy(event.post_id, post_id, 16);
    return drafting_evict_fold(state, EDITORIAL_POST_SCHEDULED, sizeof event, &event);
}

static bool drafting_evict_stale(drafting_state *state, const uint8_t post_id[16]) {
    editorial_post_stale event = {.revision = 1, .reason = 1};
    memcpy(event.post_id, post_id, 16);
    return drafting_evict_fold(state, EDITORIAL_POST_STALE, sizeof event, &event);
}

static bool drafting_evict_reject(drafting_state *state, const uint8_t post_id[16]) {
    editorial_post_rejected event = {.revision = 1, .reason = EDITORIAL_POST_REJECT_DECLINED, .actor = 1};
    memcpy(event.post_id, post_id, 16);
    return drafting_evict_fold(state, EDITORIAL_POST_REJECTED, sizeof event, &event);
}

static bool drafting_evict_withdraw(drafting_state *state, const uint8_t post_id[16]) {
    editorial_post_withdrawn event = {.revision = 1, .reason = EDITORIAL_WITHDRAW_PERSON, .actor = 1};
    memcpy(event.post_id, post_id, 16);
    return drafting_evict_fold(state, EDITORIAL_POST_WITHDRAWN, sizeof event, &event);
}

static bool drafting_evict_move(drafting_state *state, const uint8_t post_id[16], uint8_t post_state) {
    switch (post_state) {
    case EDITORIAL_POST_DRAFT:
        return true;
    case EDITORIAL_POST_STALE_STATE:
        return drafting_evict_stale(state, post_id);
    case EDITORIAL_POST_APPROVED_STATE:
        return drafting_evict_approve(state, post_id);
    case EDITORIAL_POST_SCHEDULED_STATE:
        return drafting_evict_schedule(state, post_id);
    case EDITORIAL_POST_REJECTED_STATE:
        return drafting_evict_reject(state, post_id);
    case EDITORIAL_POST_WITHDRAWN_STATE:
        return drafting_evict_withdraw(state, post_id);
    default:
        return false;
    }
}

bool drafting_evict_post(drafting_state *state, uint32_t event_number, uint8_t post_state) {
    editorial_post_drafted event = {.revision = 1, .channel = 1, .brand = 1, .lang = {'e', 'n'}, .origin = 1};
    const drafting_post *post;
    drafting_evict_id(event.event_id, event_number);
    drafting_evict_id(event.post_id, event_number);
    event.post_id[0] = 0xA1u;
    if (!drafting_evict_fold(state, EDITORIAL_POST_DRAFTED, sizeof event, &event)) return false;
    if (!drafting_evict_move(state, event.post_id, post_state)) return false;
    post = drafting_post_find(state, event.post_id);
    return post != NULL && post->state == post_state;
}

bool drafting_evict_fill(drafting_state *state, int64_t first_end_utc) {
    drafting_init(state);
    for (uint32_t number = 1; number <= DRAFTING_EVENTS_CAP; number++) {
        if (!drafting_evict_put_now(state, number, first_end_utc + number)) return false;
    }
    return state->event_count == DRAFTING_EVENTS_CAP && state->unapplied == 0;
}
