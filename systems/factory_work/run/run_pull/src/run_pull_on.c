#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_pull/src/run_pull_glue.h"

void run_pull_on_published(const ev_view *view, const ev_head *head, const run_published *event, ev_out *out) {
    const run_pull_table *before = run_pull_read_table(view);
    run_pull_table *after;
    if (before == NULL) return;
    after = run_pull_begin(view, out);
    if (after == NULL) return;
    run_pull_table_on_published(after, head, event);
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, run_pull_need(after), before->wake_s);
}

void run_pull_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    run_pull_table *after = run_pull_begin(view, out);
    run_pull_slot *due;
    if (after == NULL) return;
    run_pull_table_on_tick(after, head, event);
    due = run_pull_due(after);
    if (due != NULL && run_pull_send_ask(out, due, head->seq)) {
        run_wanted asked = {.run_id = steps_id(head->seq, STEPS_PULL)};
        run_pull_table_on_wanted(after, head, &asked);
    }
    (void)clockwake_after_tick(out, RUN_CLOCK_WAKE, run_pull_need(after), event);
}

static void tell_counts(ev_out *out, const run_pull_slot *slot, const pull_state *state) {
    run_pull_seen seen = {.run_id = slot->run_id, .pull = slot->pull, .total = state->total, .passed = state->passed,
                          .failed = state->failed, .pending = state->pending, .state = state->state};
    if (slot->has != 0u && pull_same(&slot->seen, state)) return;
    (void)run_pull_emit_seen(out, &seen);
}

static void tell_merge(ev_out *out, const run_pull_slot *slot, const pull_state *state) {
    run_pull_merge told = {.run_id = slot->run_id, .pull = slot->pull, .merge = state->merge};
    if (state->state != PULL_OPEN || state->merge == PULL_MERGE_UNTOLD || state->merge == slot->seen.merge) return;
    (void)run_pull_emit_merge(out, &told);
}

void run_pull_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_pull_table *table = run_pull_read_table(view);
    const run_pull_slot *slot = run_pull_step_find(table, event->run_id);
    const unsigned char *bytes;
    uint32_t len = 0;
    pull_state state;
    (void)head;
    if (slot == NULL || event->stream != PROC_STREAM_STDOUT || event->index != 0u) return;
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL || !pull_read(bytes, len, &state)) return;
    tell_counts(out, slot, &state);
    tell_merge(out, slot, &state);
}

static void ending_post(const ev_view *view, ev_out *out, uint64_t step_id, bool good) {
    const run_pull_table *before = run_pull_read_table(view);
    run_pull_table *after;
    if (before == NULL || run_pull_step_find(before, step_id) == NULL) return;
    after = run_pull_begin(view, out);
    if (after == NULL) return;
    run_pull_table_on_end(after, step_id, good);
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, run_pull_need(after), before->wake_s);
}

void run_pull_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    (void)head;
    ending_post(view, out, event->run_id, run_pull_exited_good(event));
}

void run_pull_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    (void)head;
    ending_post(view, out, event->run_id, false);
}

void run_pull_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    (void)head;
    ending_post(view, out, event->run_id, false);
}

void run_pull_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    (void)head;
    ending_post(view, out, event->run_id, false);
}

void run_pull_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    ending_post(view, out, event->run_id, false);
}

void run_pull_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    ending_post(view, out, event->run_id, false);
}

void run_pull_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    (void)head;
    ending_post(view, out, event->run_id, false);
}

void run_pull_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    run_pull_table *after = run_pull_begin(view, out);
    if (after == NULL) return;
    run_pull_table_on_boot(after, head, event);
    (void)clockwake_after_start(out, RUN_CLOCK_WAKE, run_pull_need(after));
}
