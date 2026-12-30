#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_book/posting_book_verdict.h"
#include "systems/posting/shared/posting_event_book/posting_event_book.h"

static const uint32_t EVENT_NONE = UINT32_MAX;

static uint64_t event_prefix_of(const uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES]) {
    uint64_t prefix = 0;
    memcpy(&prefix, event_id, sizeof prefix);
    return prefix;
}

uint32_t posting_event_book_find(const posting_event_book_event *events, const uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES]) {
    const uint64_t wanted = event_prefix_of(event_id);
    for (uint32_t idx = 0; idx < POSTING_EVENT_BOOK_ROWS; idx++) {
        if (event_prefix_of(events[idx].event_id) != wanted) continue;
        if (events[idx].used != 0 && memcmp(events[idx].event_id, event_id, POSTING_EVENT_BOOK_ID_BYTES) == 0) return idx;
    }
    return EVENT_NONE;
}

typedef struct pinned_events {
    const posting_event_book_event *events;
    posting_book_seats pinned;
} pinned_events;

static void pin_the_week(pinned_events *pins, const posting_book_seats *week_events) {
    for (uint32_t word = 0; word < POSTING_BOOK_SEAT_WORDS; word++) pins->pinned.words[word] |= week_events->words[word];
}

static pinned_events pins_of(const posting_event_book_seats *seats) {
    pinned_events pins = {.events = seats->events};
    for (uint32_t index = 0; index < POSTING_BOOK_POSTS; index++) {
        const posting_book_post *post = &seats->posts[index];
        uint32_t slot = post->used != 0 ? posting_event_book_find(seats->events, post->event_id) : EVENT_NONE;
        if (slot != EVENT_NONE) posting_book_seats_put(&pins.pinned, slot, true);
        if (post->used != 0) pin_the_week(&pins, &post->week_events);
    }
    return pins;
}

static posting_event_seat seat_at(const void *raw, uint32_t index) {
    const pinned_events *pins = raw;
    const posting_event_book_event *item = &pins->events[index];
    return (posting_event_seat){.event_id = item->event_id, .end_utc = item->end_utc, .order = item->order, .has_core = item->has_core,
                                .is_pinned = posting_book_seats_have(&pins->pinned, index) ? 1u : 0u};
}

static uint32_t unused_event(const posting_event_book_event *events) {
    for (uint32_t idx = 0; idx < POSTING_EVENT_BOOK_ROWS; idx++) {
        if (events[idx].used == 0) return idx;
    }
    return EVENT_NONE;
}

static uint32_t seat_given_up(const posting_event_book_seats *seats, const posting_event_fact *fact) {
    const pinned_events pins = pins_of(seats);
    const posting_event_seats table = {.state = &pins, .seat_at = seat_at, .count = POSTING_EVENT_BOOK_ROWS};
    return posting_event_seats_free(seats->times, &table, fact);
}

uint32_t posting_event_book_place(const posting_event_book_seats *seats, const posting_event_fact *fact) {
    bool ended = posting_event_times_phase(seats->times, fact->event_id) == POSTING_EVENT_ENDED;
    uint32_t slot = posting_event_book_find(seats->events, fact->event_id);
    if (slot != EVENT_NONE) return slot;
    if (!ended || fact->kind == POSTING_EVENT_CORE) slot = unused_event(seats->events);
    if (slot != EVENT_NONE) return slot;
    slot = seat_given_up(seats, fact);
    if (slot >= POSTING_EVENT_BOOK_ROWS) slot = EVENT_NONE;
    ended = ended && posting_event_times_is_late(seats->times, fact->time_us);
    if (slot == EVENT_NONE && !ended && *seats->dropped < UINT32_MAX) *seats->dropped += 1u;
    return slot;
}

uint32_t posting_event_book_count(const posting_event_book_event *events) {
    uint32_t used = 0;
    for (uint32_t idx = 0; idx < POSTING_EVENT_BOOK_ROWS; idx++) {
        if (events[idx].used != 0) used++;
    }
    return used;
}

void posting_event_book_open(posting_event_book_event *event, const uint8_t event_id[POSTING_EVENT_BOOK_ID_BYTES], uint64_t order) {
    if (event->used == 0 || memcmp(event->event_id, event_id, POSTING_EVENT_BOOK_ID_BYTES) != 0) {
        memset(event, 0, sizeof *event);
        memcpy(event->event_id, event_id, POSTING_EVENT_BOOK_ID_BYTES);
    }
    event->order = order;
    event->used = 1;
}

posting_route_subject posting_event_book_subject(const posting_event_book_event *events, const posting_book_post *post) {
    uint32_t slot = posting_event_book_find(events, post->event_id);
    posting_route_subject subject = {.channel = post->channel, .brand = post->brand, .kind = post->kind, .is_named = 1,
                                     .lang = {post->lang[0], post->lang[1]}};
    if (!posting_approval_has_no_event(post->event_id)) subject.needs_route = 1;
    if (slot == EVENT_NONE || events[slot].has_core == 0) return subject;
    subject.brand = events[slot].brand;
    subject.extra_brands = events[slot].extra_brands;
    subject.kind = events[slot].kind;
    if (events[slot].has_name == 0 || events[slot].name_len == 0) subject.is_named = 0;
    return subject;
}

bool posting_event_book_has_event_of(const posting_event_book_event *events, const posting_book_post *post) {
    uint32_t slot = posting_event_book_find(events, post->event_id);
    return posting_approval_has_no_event(post->event_id) || (slot != EVENT_NONE && events[slot].has_core != 0);
}
