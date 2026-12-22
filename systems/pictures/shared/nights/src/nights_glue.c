#include <stddef.h>
#include <string.h>

#include "systems/pictures/shared/nights/src/nights_internal.h"

static void nights_book_thunk_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    nights_book_on_event_set(state, head, &event);
}

static void nights_book_thunk_named(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    nights_book_on_named(state, head, &event, tail);
}

static void nights_book_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    nights_book_on_removed(state, head, &event);
}

static void nights_book_thunk_series(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    nights_book_on_series(state, head, &event);
}

static void nights_book_thunk_content(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_content_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    nights_book_on_content(state, head, &event, tail);
}

static void nights_book_thunk_images(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_images_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    nights_book_on_images(state, head, &event, tail);
}

static void nights_book_thunk_ok_given(void *state, const ev_head *head, const unsigned char *payload) {
    sets_ok_given event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    nights_book_on_ok_given(state, head, &event, tail);
}

static void nights_book_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    nights_book_on_tick(state, head, &event);
}

static const ev_fold nights_book_folds[] = {
    {.kind = PICTURES_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .fold = nights_book_thunk_event_set},
    {.kind = PICTURES_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name), .entry = &calendar_event_named_entry,
     .fold = nights_book_thunk_named},
    {.kind = PICTURES_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .fold = nights_book_thunk_removed},
    {.kind = PICTURES_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series), .entry = &calendar_event_series_set_entry,
     .fold = nights_book_thunk_series},
    {.kind = PICTURES_FOREIGN_CALENDAR_EVENT_CONTENT_SET, .least = sizeof(calendar_event_content_set), .entry = &calendar_event_content_set_entry,
     .fold = nights_book_thunk_content},
    {.kind = PICTURES_FOREIGN_CALENDAR_EVENT_IMAGES_SET, .least = sizeof(calendar_event_images_set), .entry = &calendar_event_images_set_entry,
     .fold = nights_book_thunk_images},
    {.kind = SETS_OK_GIVEN, .least = sizeof(sets_ok_given), .entry = &sets_ok_given_entry,
     .fold = nights_book_thunk_ok_given},
    {.kind = SETS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = nights_book_thunk_tick},
};

static const ev_selector nights_selectors[] = {
    {.name = "pictures.nights", .offset = offsetof(nights_state, book), .bytes = sizeof(nights_book),
     .folds = nights_book_folds, .fold_count = sizeof nights_book_folds / sizeof nights_book_folds[0]},
};

const ev_module nights_module = {
    .name = "pictures.nights",
    .selectors = nights_selectors,
    .selector_count = sizeof nights_selectors / sizeof nights_selectors[0],
    .state_bytes = sizeof(nights_state),
};
