#include <string.h>

#include "lib/mod/caller/catalog/caller_checks.h"
#include "lib/mod/members/people_book/src/people_book_glue.h"
#include "lib/mod/members/people_book/src/people_book_inner.h"

void people_owners_take(people_owners *owners, const people_owners_set *event, ev_bytes tail) {
    uint32_t room = tail.bytes == NULL ? 0u : tail.len / sizeof owners->rows[0] & UINT32_MAX;
    uint32_t count = event->count < room ? event->count : room;
    memset(owners, 0, sizeof *owners);
    owners->count = count < PEOPLE_OWNERS_MOST ? count : PEOPLE_OWNERS_MOST;
    owners->digest_key = event->digest_key;
    if (owners->count > 0u) memcpy(owners->rows, tail.bytes, owners->count * sizeof owners->rows[0]);
}

void people_book_owners_on_set(people_owners *state, const ev_head *head, const people_owners_set *event, ev_bytes tail) {
    (void)head;
    people_owners_take(state, event, tail);
}

void people_book_run_on_owners_set(people_run *state, const ev_head *head, const people_owners_set *event, ev_bytes tail) {
    (void)head;
    (void)event;
    (void)tail;
    state->heard = 1;
    state->told = 0;
}

void people_book_run_on_known(people_run *state, const ev_head *head, const caller_known_sealed *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    if ((event->conn & UINT32_MAX) != 0u || !caller_is_of_start(event->conn, state->starts)) return;
    if (event->person > state->told) state->told = event->person;
}

void people_book_run_on_tick(people_run *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void people_book_run_on_wake(people_run *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void people_book_run_on_started(people_run *state, const ev_head *head, const ev_started *event) {
    (void)head;
    memset(state, 0, sizeof *state);
    state->starts = event->starts;
}
