#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

clockwake_need run_screen_need_view(const ev_view *view, int64_t time_us) {
    (void)time_us;
    return run_screen_need(run_screen_read_view(view), run_screen_read_outputs(view), run_screen_read_ledger(view));
}

const clockwake_probe run_screen_clock_probe = {
    .selector = "run.screen", .wake_offset = offsetof(run_view, wake_s), .need = run_screen_need_view};

void run_screen_on_answered(const ev_view *view, const ev_head *head, const run_answered *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = {.seconds = RUN_SCREEN_BEAT_S, .data_time = false};
    (void)head;
    if (screen == NULL || event->answer != RUN_ANSWER_TAKEN) return;
    if (event->verb != RUN_VERB_START && event->verb != RUN_VERB_RETRY) return;
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, need, screen->wake_s);
}

void run_screen_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = {.seconds = RUN_SCREEN_ASK_S, .data_time = false};
    (void)head;
    if (screen == NULL || event->run_id != screen->run_id) return;
    if (event->stream != RUN_SCREEN_STREAM) return;
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, need, screen->wake_s);
}

static void run_screen_ask(ev_out *out, uint64_t run_id, uint64_t first, uint64_t left) {
    run_output_wanted ask = {.run_id = run_id, .first = first, .count = RUN_OUTPUT_LINES_MAX,
                             .stream = RUN_SCREEN_STREAM};
    if (left < RUN_OUTPUT_LINES_MAX) ask.count = left & UINT32_MAX;
    (void)run_screen_emit_ask(out, &ask);
}

static bool ask_more(const ev_view *view, const run_view *screen, ev_out *out) {
    uint64_t total = run_screen_total(screen, run_screen_read_outputs(view));
    uint64_t first = run_screen_ask_from(screen, total);
    if (first >= total) return false;
    run_screen_ask(out, screen->run_id, first, total - first);
    return true;
}

void run_screen_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = {.seconds = 0, .data_time = false};
    (void)head;
    if (screen == NULL) return;
    if (run_screen_beats(run_screen_read_ledger(view))) need.seconds = RUN_SCREEN_BEAT_S;
    if (ask_more(view, screen, out)) need.seconds = RUN_SCREEN_ASK_S;
    (void)clockwake_after_tick(out, RUN_CLOCK_WAKE, need, event);
}

void run_screen_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)head;
    (void)event;
    (void)clockwake_after_start(out, RUN_CLOCK_WAKE, run_screen_need_view(view, 0));
}
