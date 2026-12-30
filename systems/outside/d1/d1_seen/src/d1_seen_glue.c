#include <stddef.h>
#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static void d1_seen_rows_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_go(state, head, &event);
}

static void d1_seen_rows_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_result(state, head, &event);
}

static void d1_seen_rows_thunk_put_event(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_put_event(state, head, &event);
}

static void d1_seen_rows_thunk_put_name(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_seen_rows_on_put_name(state, head, &event, tail);
}

static void d1_seen_rows_thunk_put_slug(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_seen_rows_on_put_slug(state, head, &event, tail);
}

static void d1_seen_rows_thunk_put_event_series(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_put_event_series(state, head, &event);
}

static void d1_seen_rows_thunk_put_series(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_series event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_seen_rows_on_put_series(state, head, &event, tail);
}

static void d1_seen_rows_thunk_drop_event_gap(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event_gap event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_drop_event_gap(state, head, &event);
}

static void d1_seen_rows_thunk_drop_series_gap(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event_gap event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_drop_series_gap(state, head, &event);
}

static void d1_seen_rows_thunk_put_resv(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_core event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_seen_rows_on_put_resv(state, head, &event, tail);
}

static void d1_seen_rows_thunk_put_cancelled(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_cancelled event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_put_cancelled(state, head, &event);
}

static void d1_seen_rows_thunk_resv_set(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_core event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_seen_rows_on_resv_set(state, head, &event, tail);
}

static void d1_seen_rows_thunk_resv_drop(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_removal event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_resv_drop(state, head, &event);
}

static void d1_seen_rows_thunk_resv_removed(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_removal event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_resv_removed(state, head, &event);
}

static void d1_seen_rows_thunk_put_content(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_content event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_seen_rows_on_put_content(state, head, &event, tail);
}

static void d1_seen_rows_thunk_put_tickets(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_tickets event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_seen_rows_on_put_tickets(state, head, &event, tail);
}

static void d1_seen_rows_thunk_put_images(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_images event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_seen_rows_on_put_images(state, head, &event, tail);
}

static void d1_seen_rows_thunk_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_event_removed(state, head, &event);
}

static void d1_seen_rows_thunk_pull_again(void *state, const ev_head *head, const unsigned char *payload) {
    d1_pull_again event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_pull_again(state, head, &event);
}

static void d1_seen_rows_thunk_run_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    sync_run_wanted event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_run_wanted(state, head, &event);
}

static void d1_seen_rows_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    d1_seen_rows_on_rt_started(state, head, &event);
}

static const ev_entry *const d1_seen_slots[] = {&sync_run_wanted_entry};

static const ev_fold d1_seen_rows_folds[] = {
    {.kind = D1_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = d1_seen_rows_thunk_go},
    {.kind = D1_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = d1_seen_rows_thunk_result},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, .least = sizeof(calendar_put_event), .entry = &calendar_put_event_entry,
     .fold = d1_seen_rows_thunk_put_event},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_NAME, .least = sizeof(calendar_put_name), .entry = &calendar_put_name_entry,
     .fold = d1_seen_rows_thunk_put_name},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG, .least = sizeof(calendar_put_name), .entry = &calendar_put_slug_entry,
     .fold = d1_seen_rows_thunk_put_slug},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES, .least = sizeof(calendar_put_event_series), .entry = &calendar_put_event_series_entry,
     .fold = d1_seen_rows_thunk_put_event_series},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, .least = sizeof(calendar_put_series), .entry = &calendar_put_series_entry,
     .fold = d1_seen_rows_thunk_put_series},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP, .least = sizeof(calendar_drop_event_gap), .entry = &calendar_drop_event_gap_entry,
     .fold = d1_seen_rows_thunk_drop_event_gap},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, .least = sizeof(calendar_drop_event_gap), .entry = &calendar_drop_series_gap_entry,
     .fold = d1_seen_rows_thunk_drop_series_gap},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_PUT, .least = sizeof(reservations_core), .entry = &reservations_put_entry,
     .fold = d1_seen_rows_thunk_put_resv},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED, .least = sizeof(reservations_cancelled), .entry = &reservations_put_cancelled_entry,
     .fold = d1_seen_rows_thunk_put_cancelled},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_DROP, .least = sizeof(reservations_removal), .entry = &reservations_drop_entry,
     .fold = d1_seen_rows_thunk_resv_drop},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_SET, .least = sizeof(reservations_core), .entry = &reservations_set_entry,
     .fold = d1_seen_rows_thunk_resv_set},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, .least = sizeof(reservations_removal), .entry = &reservations_removed_entry,
     .fold = d1_seen_rows_thunk_resv_removed},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT, .least = sizeof(calendar_put_content), .entry = &calendar_put_content_entry,
     .fold = d1_seen_rows_thunk_put_content},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS, .least = sizeof(calendar_put_tickets), .entry = &calendar_put_tickets_entry,
     .fold = d1_seen_rows_thunk_put_tickets},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES, .least = sizeof(calendar_put_images), .entry = &calendar_put_images_entry,
     .fold = d1_seen_rows_thunk_put_images},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .fold = d1_seen_rows_thunk_event_removed},
    {.kind = D1_PULL_AGAIN, .least = sizeof(d1_pull_again), .entry = &d1_pull_again_entry,
     .fold = d1_seen_rows_thunk_pull_again},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = d1_seen_rows_thunk_rt_started},
    {.kind = D1_SEEN_SLOT_RUN_WANTED, .least = sizeof(sync_run_wanted), .entry = &sync_run_wanted_entry,
     .fold = d1_seen_rows_thunk_run_wanted},
};

static const ev_selector d1_seen_selectors[] = {
    {.name = "d1.seen", .offset = offsetof(d1_seen_state, rows), .bytes = sizeof(d1_seen_rows),
     .folds = d1_seen_rows_folds, .fold_count = sizeof d1_seen_rows_folds / sizeof d1_seen_rows_folds[0]},
};

const ev_module d1_seen_module = {
    .name = "d1.seen",
    .selectors = d1_seen_selectors,
    .selector_count = sizeof d1_seen_selectors / sizeof d1_seen_selectors[0],
    .slots = d1_seen_slots,
    .slot_count = sizeof d1_seen_slots / sizeof d1_seen_slots[0],
    .state_bytes = sizeof(d1_seen_state),
};
