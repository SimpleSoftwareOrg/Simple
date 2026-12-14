#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static const ev_bytes no_tail = {.bytes = NULL, .len = 0, .reserved = 0};

void d1_seen_rows_on_put_event(d1_seen_rows *seen, const ev_head *head, const calendar_put_event *event) {
    d1_seen_part part = {D1_SEEN_EVENT, true, event->event_id, event, sizeof *event, no_tail};
    (void)head;
    d1_seen_note(seen, &part);
}

void d1_seen_rows_on_put_name(d1_seen_rows *seen, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    d1_seen_part part = {D1_SEEN_EVENT, false, event->event_id, event, sizeof *event, tail};
    (void)head;
    d1_seen_note(seen, &part);
}

void d1_seen_rows_on_put_slug(d1_seen_rows *seen, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    d1_seen_part part = {D1_SEEN_EVENT, false, event->event_id, event, sizeof *event, tail};
    (void)head;
    d1_seen_note(seen, &part);
}

void d1_seen_rows_on_put_event_series(d1_seen_rows *seen, const ev_head *head, const calendar_put_event_series *event) {
    d1_seen_part part = {D1_SEEN_EVENT, false, event->event_id, event, sizeof *event, no_tail};
    (void)head;
    d1_seen_note(seen, &part);
}

void d1_seen_rows_on_put_series(d1_seen_rows *seen, const ev_head *head, const calendar_put_series *event, ev_bytes tail) {
    d1_seen_part part = {D1_SEEN_SERIES, true, event->series_id, event, sizeof *event, tail};
    (void)head;
    d1_seen_note(seen, &part);
}

void d1_seen_rows_on_put(d1_seen_rows *seen, const ev_head *head, const reservations_core *event, ev_bytes tail) {
    d1_seen_part part = {D1_SEEN_RESV, true, event->reservation, event, sizeof *event, tail};
    (void)head;
    d1_seen_note(seen, &part);
}

void d1_seen_rows_on_put_cancelled(d1_seen_rows *seen, const ev_head *head, const reservations_cancelled *event) {
    d1_seen_part part = {D1_SEEN_RESV, false, event->reservation, event, sizeof *event, no_tail};
    (void)head;
    d1_seen_note(seen, &part);
}

void d1_seen_rows_on_drop_event_gap(d1_seen_rows *seen, const ev_head *head, const calendar_drop_event_gap *event) {
    (void)head;
    d1_seen_drop_gap(seen, D1_SEEN_EVENT, event);
}

void d1_seen_rows_on_drop_series_gap(d1_seen_rows *seen, const ev_head *head, const calendar_drop_event_gap *event) {
    (void)head;
    d1_seen_drop_gap(seen, D1_SEEN_SERIES, event);
}

void d1_seen_rows_on_drop(d1_seen_rows *seen, const ev_head *head, const reservations_removal *event) {
    (void)head;
    d1_seen_forget(seen, D1_SEEN_RESV, event->reservation);
}

void d1_seen_rows_on_pull_again(d1_seen_rows *seen, const ev_head *head, const d1_pull_again *event) {
    (void)head;
    (void)event;
    memset(seen, 0, sizeof *seen);
}

void d1_seen_rows_on_rt_started(d1_seen_rows *seen, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(seen, 0, sizeof *seen);
}
