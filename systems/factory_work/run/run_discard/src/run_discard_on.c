#include <stdint.h>

#include "systems/factory_work/run/run_discard/src/run_discard_send.h"

void run_discard_on_wanted(const ev_view *view, const ev_head *head, const run_discard_wanted *event, ev_out *out) {
    run_discard_slot fresh = {.run_id = event->run_id, .seq = head->seq};
    uint8_t why = run_discard_refusal(run_discard_read_table(view), event->run_id);
    if (why != 0u) run_discard_send_done(out, event->run_id, why);
    else run_discard_send_step(out, &fresh);
}

static void end_step(const ev_view *view, uint64_t step_id, uint8_t why, ev_out *out) {
    const run_discard_table *table = run_discard_read_table(view);
    uint32_t index = run_discard_step_index(table, step_id);
    run_discard_slot next;
    if (index >= RUN_DISCARD_SLOTS) return;
    next = run_discard_after(&table->slots[index], why);
    if (next.step < RUN_DISCARD_STEPS) run_discard_send_step(out, &next);
    else run_discard_send_done(out, next.run_id, next.reason);
}

void run_discard_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    (void)head;
    end_step(view, event->run_id, run_discard_verdict(event), out);
}

void run_discard_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    (void)head;
    end_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_discard_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    (void)head;
    end_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_discard_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    (void)head;
    end_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_discard_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    end_step(view, event->run_id, RUN_WHY_REFUSED, out);
}

static void stop_steps(const ev_view *view, uint64_t step_id, uint8_t why, ev_out *out) {
    const run_discard_table *table = run_discard_read_table(view);
    uint32_t index = run_discard_step_index(table, step_id);
    run_discard_slot next;
    if (index >= RUN_DISCARD_SLOTS) return;
    next = run_discard_after(&table->slots[index], why);
    run_discard_send_done(out, next.run_id, next.reason);
}

void run_discard_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    stop_steps(view, event->run_id, RUN_WHY_REFUSED, out);
}

void run_discard_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    (void)head;
    stop_steps(view, event->run_id, RUN_WHY_ENDED, out);
}
