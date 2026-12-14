#include <stddef.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_tally/src/knowhow_tally_glue.h"

static void knowhow_tally_saw_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_opened(state, head, &event);
}

static void knowhow_tally_saw_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_rejected(state, head, &event);
}

static void knowhow_tally_saw_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_added(state, head, &event);
}

static void knowhow_tally_saw_thunk_named(void *state, const ev_head *head, const unsigned char *payload) {
    people_named event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_named(state, head, &event);
}

static void knowhow_tally_saw_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_email_set(state, head, &event);
}

static void knowhow_tally_saw_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_removed(state, head, &event);
}

static void knowhow_tally_saw_thunk_owners_seeded(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_owners_seeded(state, head, &event);
}

static void knowhow_tally_saw_thunk_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_event_set(state, head, &event);
}

static void knowhow_tally_saw_thunk_event_named(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_event_named(state, head, &event);
}

static void knowhow_tally_saw_thunk_slugged(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_slugged(state, head, &event);
}

static void knowhow_tally_saw_thunk_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_event_removed(state, head, &event);
}

static void knowhow_tally_saw_thunk_series_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_series event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_series_set(state, head, &event);
}

static void knowhow_tally_saw_thunk_event_series_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_event_series_set(state, head, &event);
}

static void knowhow_tally_saw_thunk_series_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_series event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_series_removed(state, head, &event);
}

static void knowhow_tally_saw_thunk_role_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_role event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_role_set(state, head, &event);
}

static void knowhow_tally_saw_thunk_blob_stored(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    knowhow_tally_saw_on_blob_stored(state, head, &event);
}

static const ev_fold knowhow_tally_saw_folds[] = {
    {.kind = HOUSE_FOREIGN_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry, .fold = knowhow_tally_saw_thunk_opened},
    {.kind = HOUSE_FOREIGN_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .fold = knowhow_tally_saw_thunk_rejected},
    {.kind = HOUSE_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry, .fold = knowhow_tally_saw_thunk_added},
    {.kind = HOUSE_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry, .fold = knowhow_tally_saw_thunk_named},
    {.kind = HOUSE_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = knowhow_tally_saw_thunk_email_set},
    {.kind = HOUSE_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = knowhow_tally_saw_thunk_removed},
    {.kind = HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded), .entry = &people_owners_seeded_entry,
     .fold = knowhow_tally_saw_thunk_owners_seeded},
    {.kind = HOUSE_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .fold = knowhow_tally_saw_thunk_event_set},
    {.kind = HOUSE_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name), .entry = &calendar_event_named_entry,
     .fold = knowhow_tally_saw_thunk_event_named},
    {.kind = HOUSE_FOREIGN_CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name), .entry = &calendar_event_slugged_entry,
     .fold = knowhow_tally_saw_thunk_slugged},
    {.kind = HOUSE_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .fold = knowhow_tally_saw_thunk_event_removed},
    {.kind = HOUSE_FOREIGN_CALENDAR_SERIES_SET, .least = sizeof(calendar_put_series), .entry = &calendar_series_set_entry,
     .fold = knowhow_tally_saw_thunk_series_set},
    {.kind = HOUSE_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series),
     .entry = &calendar_event_series_set_entry, .fold = knowhow_tally_saw_thunk_event_series_set},
    {.kind = HOUSE_FOREIGN_CALENDAR_SERIES_REMOVED, .least = sizeof(calendar_drop_series), .entry = &calendar_series_removed_entry,
     .fold = knowhow_tally_saw_thunk_series_removed},
    {.kind = HOUSE_FOREIGN_STAFF_CONTRACTS_ROLE_SET, .least = sizeof(staff_role), .entry = &staff_contracts_role_set_entry,
     .fold = knowhow_tally_saw_thunk_role_set},
    {.kind = KNOWHOW_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = knowhow_tally_saw_thunk_blob_stored},
};

static const ev_selector knowhow_tally_selectors[] = {
    {.name = "knowhow.tally", .offset = offsetof(knowhow_tally_state, saw), .bytes = sizeof(knowhow_tally_saw),
     .folds = knowhow_tally_saw_folds, .fold_count = sizeof knowhow_tally_saw_folds / sizeof knowhow_tally_saw_folds[0]},
};

const ev_module knowhow_tally_module = {
    .name = "knowhow.tally",
    .selectors = knowhow_tally_selectors,
    .selector_count = sizeof knowhow_tally_selectors / sizeof knowhow_tally_selectors[0],
    .state_bytes = sizeof(knowhow_tally_state),
};
