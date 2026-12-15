#include "systems/house/knowhow/knowhow_tally/src/knowhow_tally_glue.h"

static void count(knowhow_tally_saw *state, uint32_t place) {
    if (place < KNOWHOW_TALLY_KINDS && state->saw[place] < UINT32_MAX) state->saw[place]++;
}

void knowhow_tally_saw_on_opened(knowhow_tally_saw *state, const ev_head *head, const notify_opened *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_NOTIFY_OPENED);
}

void knowhow_tally_saw_on_rejected(knowhow_tally_saw *state, const ev_head *head, const notify_rejected *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_NOTIFY_REJECTED);
}

void knowhow_tally_saw_on_added(knowhow_tally_saw *state, const ev_head *head, const people_added *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_PEOPLE_ADDED);
}

void knowhow_tally_saw_on_named(knowhow_tally_saw *state, const ev_head *head, const people_named *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_PEOPLE_NAMED);
}

void knowhow_tally_saw_on_email_set(knowhow_tally_saw *state, const ev_head *head, const people_email_set *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_PEOPLE_EMAIL_SET);
}

void knowhow_tally_saw_on_removed(knowhow_tally_saw *state, const ev_head *head, const people_removed *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_PEOPLE_REMOVED);
}

void knowhow_tally_saw_on_owners_seeded(knowhow_tally_saw *state, const ev_head *head, const people_owners_seeded *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_PEOPLE_OWNERS_SEEDED);
}

void knowhow_tally_saw_on_event_set(knowhow_tally_saw *state, const ev_head *head, const calendar_event_set *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_CALENDAR_EVENT_SET);
}

void knowhow_tally_saw_on_event_named(knowhow_tally_saw *state, const ev_head *head, const calendar_put_name *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_CALENDAR_EVENT_NAMED);
}

void knowhow_tally_saw_on_slugged(knowhow_tally_saw *state, const ev_head *head, const calendar_put_name *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_CALENDAR_EVENT_SLUGGED);
}

void knowhow_tally_saw_on_event_removed(knowhow_tally_saw *state, const ev_head *head, const calendar_drop_event *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_CALENDAR_EVENT_REMOVED);
}

void knowhow_tally_saw_on_series_set(knowhow_tally_saw *state, const ev_head *head, const calendar_put_series *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_CALENDAR_SERIES_SET);
}

void knowhow_tally_saw_on_event_series_set(knowhow_tally_saw *state, const ev_head *head, const calendar_put_event_series *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_CALENDAR_EVENT_SERIES_SET);
}

void knowhow_tally_saw_on_series_removed(knowhow_tally_saw *state, const ev_head *head, const calendar_drop_series *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_CALENDAR_SERIES_REMOVED);
}

void knowhow_tally_saw_on_role_set(knowhow_tally_saw *state, const ev_head *head, const staff_role *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_STAFF_CONTRACTS_ROLE_SET);
}

void knowhow_tally_saw_on_blob_stored(knowhow_tally_saw *state, const ev_head *head, const io_blob_stored *event) {
    (void)head;
    (void)event;
    count(state, KNOWHOW_TALLY_BLOB_STORED);
}
