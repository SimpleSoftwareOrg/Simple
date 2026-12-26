#include <string.h>

#include "lib/mod/keyring/src/keyring_glue.h"
#include "lib/mod/keyring/src/keyring_inner.h"

bool keyring_book_takes(const keyring_book *book, const keyring_book_locked *event) {
    return event->number > book->number;
}

bool keyring_told_again(const keyring_book *book, const keyring_book_locked *event) {
    return event->number == book->number && event->openers == book->openers &&
           memcmp(event->digest, book->digest, sizeof book->digest) == 0;
}

void keyring_book_on_locked(keyring_book *state, const ev_head *head, const keyring_book_locked *event) {
    (void)head;
    if (!keyring_book_takes(state, event)) return;
    memset(state, 0, sizeof *state);
    state->number = event->number;
    memcpy(state->digest, event->digest, sizeof state->digest);
    state->bytes = event->bytes;
    state->openers = event->openers;
}

void keyring_book_on_copied(keyring_book *state, const ev_head *head, const keyring_book_copied *event) {
    (void)head;
    if (event->number != state->number || memcmp(event->digest, state->digest, sizeof state->digest) != 0) return;
    for (uint32_t index = 0; index < state->machine_count; index++) {
        if (state->machines[index] == event->machine) return;
    }
    if (state->machine_count >= KEYRING_OPENERS_MOST) return;
    state->machines[state->machine_count] = event->machine;
    state->machine_count++;
}

bool keyring_refused_as_old(const keyring_run *run, const keyring_book_not_locked *event) {
    return event->reason == KEYRING_OLD_NUMBER && event->number == run->wanted_number;
}

void keyring_run_on_lock_wanted(keyring_run *state, const ev_head *head, const keyring_book_lock_wanted *event) {
    if (head->cause == 0u) return;
    state->wanted_number = event->number;
    state->wanted_openers = event->openers;
    state->wanted_why = event->why;
}

void keyring_run_on_locked(keyring_run *state, const ev_head *head, const keyring_book_locked *event) {
    (void)head;
    if (event->number <= state->locked_number) return;
    state->locked_number = event->number;
    state->tries = 0;
    if (event->number >= state->wanted_number) state->leaving &= event->openers;
}

void keyring_run_on_not_locked(keyring_run *state, const ev_head *head, const keyring_book_not_locked *event) {
    (void)head;
    if (keyring_refused_as_old(state, event) && state->tries < KEYRING_TRIES_MOST) state->tries++;
}

void keyring_run_on_added(keyring_run *state, const ev_head *head, const keyring_opener_added *event, ev_bytes tail) {
    uint64_t last = state->wanted_number > state->locked_number ? state->wanted_number : state->locked_number;
    (void)tail;
    if (head->cause != 0u) state->since_number[event->opener - 1u] = last + 1u;
}

void keyring_run_on_removed(keyring_run *state, const ev_head *head, const keyring_opener_removed *event) {
    uint8_t *left = &state->left[event->opener - 1u];
    if (head->cause == 0u) return;
    state->leaving |= keyring_bit(event->opener);
    if (event->why != KEYRING_REPLACED && event->why > *left) *left = event->why;
}

void keyring_run_on_tick(keyring_run *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void keyring_run_on_wake(keyring_run *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void keyring_run_on_started(keyring_run *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
    state->tries = 0;
}

keyring_lock keyring_lock_of(const keyring_openers *openers, const keyring_book *book, const keyring_run *run) {
    keyring_present present = keyring_present_in(openers);
    if (present.machines == 0u || present.papers == 0u) return KEYRING_LOCK_NOT_YET;
    return book->openers == present.openers && book->number >= run->wanted_number ? KEYRING_LOCK_DONE : KEYRING_LOCK_WAITS;
}

static uint64_t next_number(const keyring_book *book, const keyring_run *run) {
    uint64_t last = book->number > run->wanted_number ? book->number : run->wanted_number;
    uint64_t step = UINT64_C(1) << (run->tries < KEYRING_TRIES_MOST ? run->tries : KEYRING_TRIES_MOST);
    uint64_t room = last < INT64_MAX ? INT64_MAX - last : 0u;
    if (room == 0u) return 0;
    return last + (step < room ? step : room);
}

bool keyring_want_lock(const keyring_lists *lists, const keyring_present *after, uint8_t why, ev_out *out) {
    keyring_book_lock_wanted wanted = {.number = next_number(lists->book, lists->run), .openers = after->openers,
                                       .why = why == 0u ? KEYRING_LOCK_OPENER_IN : why};
    if (wanted.number == 0u || after->machines == 0u || after->papers == 0u) return true;
    return keyring_emit_lock_wanted(out, &wanted);
}
