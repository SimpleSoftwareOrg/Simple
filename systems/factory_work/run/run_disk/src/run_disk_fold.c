#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_disk/src/run_disk_glue.h"

void run_disk_state_on_watch(run_disk_state *state, const ev_head *head, const run_disk_watch *event) {
    uint8_t was_on = state->look.watch == RUN_DISK_WATCH_ON ? 1u : 0u;
    (void)head;
    state->look.watch = event->watch;
    if (was_on != 0u && event->watch == RUN_DISK_WATCH_ON) return;
    run_disk_rest(&state->look, 0u);
}

void run_disk_state_on_wanted(run_disk_state *state, const ev_head *head, const run_wanted *event) {
    if (!steps_is(event->run_id, STEPS_DISK, STEPS_DISK)) return;
    state->look.step_run = steps_run(event->run_id);
    state->look.learned = run_disk_learns(&state->look) ? core_at_most_u8(state->look.learned + 1u, RUN_DISK_LEARN_MOST) : 0u;
    state->look.found = 0u;
    if (state->look.last_read_us == 0 && head->time_us > 0) state->look.last_read_us = head->time_us;
}

void run_disk_state_on_free(run_disk_state *state, const ev_head *head, const run_disk_free *event, ev_bytes tail) {
    disk_book_take_free(&state->book, head, event, tail);
}

void run_disk_state_on_size(run_disk_state *state, const ev_head *head, const run_disk_size *event, ev_bytes tail) {
    uint32_t odd_before = state->book.odd;
    disk_book_take_size(&state->book, head, event, tail);
    if (state->book.odd != odd_before) return;
    if (event->state == RUN_DISK_STATE_FOUND && state->look.found < UINT8_MAX) state->look.found++;
    if (event->state <= RUN_DISK_STATE_DEPTH && head->time_us > 0) state->look.last_read_us = head->time_us;
}

void run_disk_state_on_same(run_disk_state *state, const ev_head *head, const run_disk_same *event, ev_bytes tail) {
    uint32_t odd_before = state->book.odd;
    disk_book_take_same(&state->book, head, event, tail);
    if (state->book.odd == odd_before && head->time_us > 0) state->look.last_read_us = head->time_us;
}

void run_disk_state_on_exited(run_disk_state *state, const ev_head *head, const proc_exited *event) {
    (void)head;
    run_disk_end_look(state, event->run_id, run_disk_exited_good(event));
}

void run_disk_state_on_killed(run_disk_state *state, const ev_head *head, const proc_killed *event) {
    (void)head;
    run_disk_end_look(state, event->run_id, false);
}

void run_disk_state_on_timed_out(run_disk_state *state, const ev_head *head, const proc_timed_out *event) {
    (void)head;
    run_disk_end_look(state, event->run_id, false);
}

void run_disk_state_on_unknown(run_disk_state *state, const ev_head *head, const proc_unknown *event) {
    (void)head;
    run_disk_end_look(state, event->run_id, false);
}

void run_disk_state_on_start_refused(run_disk_state *state, const ev_head *head, const proc_start_refused *event) {
    (void)head;
    run_disk_end_look(state, event->run_id, false);
}

void run_disk_state_on_refused(run_disk_state *state, const ev_head *head, const run_refused *event) {
    (void)head;
    run_disk_end_look(state, event->run_id, false);
}

void run_disk_state_on_lost(run_disk_state *state, const ev_head *head, const run_lost *event) {
    (void)head;
    run_disk_end_look(state, event->run_id, false);
}

static uint32_t disk_left_after(uint32_t left_s, uint64_t elapsed) {
    uint32_t span;
    if (elapsed >= left_s) return 0u;
    span = core_at_most_u32(elapsed, left_s);
    return left_s - span;
}

void run_disk_state_on_tick(run_disk_state *state, const ev_head *head, const clock_tick *event) {
    uint64_t elapsed = (uint64_t)event->missed + 1u;
    (void)head;
    state->look.wake_s = 0u;
    if (state->look.watch != RUN_DISK_WATCH_ON || state->look.step_run != 0u) return;
    if (state->look.fresh_left == 0u) state->look.left_s = disk_left_after(state->look.left_s, elapsed);
    state->look.fresh_left = 0u;
}

void run_disk_state_on_wake(run_disk_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->look.wake_s = clockwake_fold(state->look.wake_s, event);
}

void run_disk_state_on_boot(run_disk_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    if (state->book.roots[0].state == 0u && state->book.roots[0].path_bytes == 0u) disk_book_init(&state->book);
    state->look.wake_s = 0u;
    if (state->look.step_run != 0u) return;
    run_disk_rest(&state->look, 0u);
}
