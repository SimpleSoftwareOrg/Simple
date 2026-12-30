#include "systems/outside/shared/outside_venue/src/outside_venue_glue.h"
#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

void outside_venue_all_on_event_set(outside_venue_venue *state, const ev_head *head, const calendar_event_set *event) {
    (void)head;
    outside_venue_apply_event_set(&state->calendar, event);
}

void outside_venue_all_on_event_named(outside_venue_venue *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    (void)head;
    outside_venue_apply_event_text(&state->calendar, event, tail, false);
}

void outside_venue_all_on_event_slugged(outside_venue_venue *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    (void)head;
    outside_venue_apply_event_text(&state->calendar, event, tail, true);
}

void outside_venue_all_on_event_removed(outside_venue_venue *state, const ev_head *head, const calendar_drop_event *event) {
    (void)head;
    outside_venue_apply_event_removed(&state->calendar, event);
}

void outside_venue_all_on_event_series_set(outside_venue_venue *state, const ev_head *head, const calendar_put_event_series *event) {
    (void)head;
    outside_venue_apply_event_series_set(&state->calendar, event);
}

void outside_venue_all_on_series_set(outside_venue_venue *state, const ev_head *head, const calendar_put_series *event, ev_bytes tail) {
    (void)head;
    outside_venue_apply_series_set(&state->calendar, event, tail);
}

void outside_venue_all_on_series_removed(outside_venue_venue *state, const ev_head *head, const calendar_drop_series *event) {
    (void)head;
    outside_venue_apply_series_removed(&state->calendar, event);
}

void outside_venue_all_on_book_requested(outside_venue_venue *state, const ev_head *head, const reservations_requested *event, ev_bytes tail) {
    outside_venue_apply_requested(&state->reservations, head, event, tail);
}

void outside_venue_all_on_book_applied(outside_venue_venue *state, const ev_head *head, const reservations_outcome *event) {
    (void)head;
    outside_venue_apply_applied(&state->reservations, event);
}

void outside_venue_all_on_book_failed(outside_venue_venue *state, const ev_head *head, const reservations_outcome *event) {
    (void)head;
    outside_venue_apply_failed(&state->reservations, event);
}

void outside_venue_all_on_book_change_forgotten(outside_venue_venue *state, const ev_head *head, const reservations_forgotten *event) {
    (void)head;
    outside_venue_apply_forgotten(&state->reservations, event);
}

void outside_venue_all_on_book_set(outside_venue_venue *state, const ev_head *head, const reservations_core *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    outside_venue_apply_set(&state->reservations, event);
}

void outside_venue_all_on_book_removed(outside_venue_venue *state, const ev_head *head, const reservations_removal *event) {
    (void)head;
    outside_venue_apply_removed(&state->reservations, event);
}
