#include <stddef.h>
#include <string.h>

#include "systems/venue/shared/venue_calendar_content/src/venue_calendar_content_glue.h"

static void venue_calendar_content_all_thunk_content_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_content_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_calendar_content_all_on_content_set(state, head, &event, tail);
}

static void venue_calendar_content_all_thunk_tickets_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_tickets_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_calendar_content_all_on_tickets_set(state, head, &event, tail);
}

static void venue_calendar_content_all_thunk_images_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_images_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_calendar_content_all_on_images_set(state, head, &event, tail);
}

static void venue_calendar_content_all_thunk_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    venue_calendar_content_all_on_event_removed(state, head, &event);
}

static const ev_fold venue_calendar_content_all_folds[] = {
    {.kind = CALENDAR_EVENT_CONTENT_SET, .least = sizeof(calendar_event_content_set),
     .entry = &calendar_event_content_set_entry, .fold = venue_calendar_content_all_thunk_content_set},
    {.kind = CALENDAR_EVENT_TICKETS_SET, .least = sizeof(calendar_event_tickets_set),
     .entry = &calendar_event_tickets_set_entry, .fold = venue_calendar_content_all_thunk_tickets_set},
    {.kind = CALENDAR_EVENT_IMAGES_SET, .least = sizeof(calendar_event_images_set),
     .entry = &calendar_event_images_set_entry, .fold = venue_calendar_content_all_thunk_images_set},
    {.kind = CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .fold = venue_calendar_content_all_thunk_event_removed},
};

static const ev_selector venue_calendar_content_selectors[] = {
    {.name = "venue.calendar_content", .offset = offsetof(venue_calendar_content_state, content),
     .bytes = sizeof(venue_calendar_content), .folds = venue_calendar_content_all_folds,
     .fold_count = sizeof venue_calendar_content_all_folds / sizeof venue_calendar_content_all_folds[0]},
};

const ev_module venue_calendar_content_module = {
    .name = "venue.calendar_content",
    .selectors = venue_calendar_content_selectors,
    .selector_count = sizeof venue_calendar_content_selectors / sizeof venue_calendar_content_selectors[0],
    .state_bytes = sizeof(venue_calendar_content_state),
};
