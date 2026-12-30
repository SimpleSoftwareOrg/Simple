#include <string.h>

#include "systems/posting/editorial/posts/tests/posts_rows_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

static uint64_t posts_rows_source;
static posts_draft_req posts_rows_draft;
static calendar_image_row posts_rows_image;
static unsigned char posts_rows_room[sizeof(calendar_event_images_set) + sizeof(calendar_image_row)];

void posts_rows_set_source(uint64_t source_seq) {
    posts_rows_source = source_seq;
}

calendar_event_set posts_rows_event(uint32_t number, int64_t end_utc) {
    calendar_event_set event = {.start_utc = end_utc, .end_utc = end_utc, .brand = 1, .status = 1};
    test_make_id(event.event_id, 0xE0, number);
    return event;
}

bool posts_rows_fold_event(const calendar_event_set *event, int64_t now_utc) {
    ev_head head = {.len = sizeof *event, .kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .seq = 1,
                    .cause = posts_rows_source, .time_us = now_utc * 1000000};
    return posts_fold(&test_state, &head, event);
}

bool posts_rows_event_at(uint32_t number, int64_t end_utc, int64_t now_utc) {
    calendar_event_set event = posts_rows_event(number, end_utc);
    return posts_rows_fold_event(&event, now_utc);
}

bool posts_rows_image_at(uint32_t number, int64_t now_utc) {
    static const char url[] = "https://media.club.example/e/one.jpg";
    calendar_event_images_set event = {.count = 1};
    ev_head head = {.len = sizeof posts_rows_room, .kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, .seq = 1,
                    .cause = posts_rows_source, .time_us = now_utc * 1000000};
    test_make_id(event.event_id, 0xE0, number);
    posts_rows_image = (calendar_image_row){.order = 1, .var_len = 6, .url_len = sizeof url - 1u};
    memcpy(posts_rows_image.variant, "square", 6);
    memcpy(posts_rows_image.url, url, sizeof url - 1u);
    memcpy(posts_rows_room, &event, sizeof event);
    memcpy(posts_rows_room + sizeof event, &posts_rows_image, sizeof posts_rows_image);
    return posts_fold(&test_state, &head, posts_rows_room);
}

bool posts_rows_post(uint32_t post_number, uint32_t event_number, int64_t start_utc) {
    posts_rows_draft = test_draft_req(post_number, 1, POSTS_ACTOR_SYSTEM, "Evening");
    test_make_id(posts_rows_draft.fact.event_id, 0xE0, event_number);
    posts_rows_draft.fact.event_start_utc = start_utc;
    return test_fold_draft(&posts_rows_draft, 1000, post_number);
}

const posts_event_images *posts_rows_find(uint32_t number) {
    uint8_t event_id[16];
    test_make_id(event_id, 0xE0, number);
    for (uint32_t row = 0; row < POSTS_EVENTS_CAP; row++) {
        if (test_state.events[row].used == 0) continue;
        if (memcmp(test_state.events[row].event_id, event_id, 16) == 0) return &test_state.events[row];
    }
    return NULL;
}

uint32_t posts_rows_held(uint32_t first, uint32_t last) {
    uint32_t held = 0;
    for (uint32_t number = first; number <= last; number++) {
        if (posts_rows_find(number) != NULL) held += 1u;
    }
    return held;
}
