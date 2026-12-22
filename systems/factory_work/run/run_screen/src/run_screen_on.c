#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

clockwake_need run_screen_need_view(const ev_view *view, int64_t time_us) {
    (void)time_us;
    return run_screen_need(run_screen_read_view(view), run_screen_read_outputs(view));
}

const clockwake_probe run_screen_clock_probe = {
    .selector = "run.screen", .wake_offset = offsetof(run_view, wake_s), .need = run_screen_need_view};

void run_screen_on_pressed(const ev_view *view, const ev_head *head, const run_screen_pressed *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    run_brief_wanted want = {.run_id = head->seq, .wall_limit_ms = RUN_SCREEN_WALL_MS, .issue = RUN_SCREEN_ISSUE};
    run_container_stop stop = {.run_id = 0};
    if (screen == NULL) return;
    if (event->button == RUN_BUTTON_START && !run_screen_live(screen)) (void)run_screen_emit_wanted(out, &want);
    if (event->button != RUN_BUTTON_STOP || !run_screen_stoppable(screen)) return;
    stop.run_id = screen->run_id;
    (void)run_screen_emit_stop(out, &stop);
}

void run_screen_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = {.seconds = RUN_SCREEN_ASK_S, .data_time = false};
    (void)head;
    if (screen == NULL || screen->phase == RUN_SCREEN_IDLE || event->run_id != screen->run_id) return;
    if (event->stream != RUN_SCREEN_STREAM) return;
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, need, screen->wake_s);
}

static void run_screen_ask(ev_out *out, uint64_t run_id, uint64_t first, uint64_t left) {
    run_output_wanted ask = {.run_id = run_id, .first = first, .count = RUN_OUTPUT_LINES_MAX,
                             .stream = RUN_SCREEN_STREAM};
    if (left < RUN_OUTPUT_LINES_MAX) ask.count = left & UINT32_MAX;
    (void)run_screen_emit_ask(out, &ask);
}

void run_screen_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = {.seconds = RUN_SCREEN_ASK_S, .data_time = false};
    uint64_t total = run_screen_total(screen, run_screen_read_outputs(view));
    uint64_t first;
    (void)head;
    if (screen == NULL || total == 0u) return;
    first = run_screen_ask_from(screen, total);
    if (first >= total) return;
    run_screen_ask(out, screen->run_id, first, total - first);
    (void)clockwake_after_tick(out, RUN_CLOCK_WAKE, need, event);
}

void run_screen_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)head;
    (void)event;
    (void)clockwake_after_start(out, RUN_CLOCK_WAKE, run_screen_need(run_screen_read_view(view), run_screen_read_outputs(view)));
}
