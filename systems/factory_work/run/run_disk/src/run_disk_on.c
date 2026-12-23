#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_disk/src/run_disk_glue.h"

void run_disk_on_watch(const ev_view *view, const ev_head *head, const run_disk_watch *event, ev_out *out) {
    const run_disk_state *before = run_disk_read_state(view);
    run_disk_scratch *scratch = run_disk_begin(view, out);
    if (before == NULL || scratch == NULL) return;
    run_disk_state_on_watch(&scratch->state, head, event);
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, run_disk_need(&scratch->state), before->look.wake_s);
}

void run_disk_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    run_disk_scratch *scratch = run_disk_begin(view, out);
    if (scratch == NULL) return;
    run_disk_state_on_tick(&scratch->state, head, event);
    if (scratch->state.look.watch == RUN_DISK_WATCH_ON &&
        scratch->state.look.step_run == 0u &&
        scratch->state.look.left_s == 0u) {
        if (run_disk_send_ask(out, scratch, head)) {
            run_wanted asked = {.run_id = steps_id(head->seq, STEPS_DISK)};
            run_disk_state_on_wanted(&scratch->state, head, &asked);
        }
    }
    (void)clockwake_after_tick(out, RUN_CLOCK_WAKE, run_disk_need(&scratch->state), event);
}

static void scan_stored_chunk(ev_out *out, run_disk_scratch *scratch, const ev_head *head, core_str_t rest) {
    core_str_t text;
    while (diskline_next(&rest, &text)) {
        if (diskline_read(text, &scratch->line)) run_disk_take_line(out, scratch, head);
    }
    run_disk_send_same(out, scratch, head);
}

void run_disk_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_disk_state *before = run_disk_read_state(view);
    run_disk_scratch *scratch;
    const unsigned char *bytes;
    uint32_t len = 0u;
    if (event->stream != PROC_STREAM_STDOUT || !run_disk_active_step(before, event->run_id)) return;
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL || len == 0u) return;
    scratch = run_disk_begin(view, out);
    if (scratch == NULL) return;
    scan_stored_chunk(out, scratch, head, (core_str_t){.ptr = (const char *)bytes, .len = len});
}

static void disk_ending_post(const ev_view *view, ev_out *out, uint64_t step_id, bool good) {
    const run_disk_state *before = run_disk_read_state(view);
    run_disk_scratch *scratch;
    if (!run_disk_active_step(before, step_id)) return;
    scratch = run_disk_begin(view, out);
    if (scratch == NULL) return;
    run_disk_end_look(&scratch->state, step_id, good);
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, run_disk_need(&scratch->state), before->look.wake_s);
}

void run_disk_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    (void)head;
    disk_ending_post(view, out, event->run_id, run_disk_exited_good(event));
}

void run_disk_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    (void)head;
    disk_ending_post(view, out, event->run_id, false);
}

void run_disk_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    (void)head;
    disk_ending_post(view, out, event->run_id, false);
}

void run_disk_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    (void)head;
    disk_ending_post(view, out, event->run_id, false);
}

void run_disk_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    disk_ending_post(view, out, event->run_id, false);
}

void run_disk_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    disk_ending_post(view, out, event->run_id, false);
}

void run_disk_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    (void)head;
    disk_ending_post(view, out, event->run_id, false);
}

void run_disk_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    run_disk_scratch *scratch = run_disk_begin(view, out);
    if (scratch == NULL) return;
    run_disk_state_on_boot(&scratch->state, head, event);
    (void)clockwake_after_start(out, RUN_CLOCK_WAKE, run_disk_need(&scratch->state));
}
