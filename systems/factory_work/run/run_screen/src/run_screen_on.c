#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

clockwake_need run_screen_need_view(const ev_view *view, int64_t time_us) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = run_screen_need(screen, run_screen_read_outputs(view), run_screen_read_ledger(view));
    return clockwake_least(need, run_screen_age_need(time_us, run_screen_read_issues(view)));
}

const clockwake_probe run_screen_clock_probe = {
    .selector = "run.screen", .wake_offset = offsetof(run_view, wake_s), .need = run_screen_need_view};

void run_screen_on_answered(const ev_view *view, const ev_head *head, const run_answered *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = run_screen_age_need(head->time_us, run_screen_read_issues(view));
    bool starts = event->answer == RUN_ANSWER_TAKEN && (event->verb == RUN_VERB_START || event->verb == RUN_VERB_RETRY);
    if (screen == NULL) return;
    if (starts) need = clockwake_least(need, (clockwake_need){.seconds = RUN_SCREEN_BEAT_S, .data_time = false});
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, need, screen->wake_s);
}

void run_screen_on_listed(const ev_view *view, const ev_head *head, const run_issues_listed *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    (void)head;
    (void)event;
    if (screen == NULL) return;
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, run_screen_fresh_need(), screen->wake_s);
}

void run_screen_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = {.seconds = RUN_SCREEN_ASK_S, .data_time = false};
    (void)head;
    if (screen == NULL || event->run_id != run_screen_followed(screen)) return;
    if (event->stream != RUN_SCREEN_STREAM) return;
    (void)clockwake_after_step(out, RUN_CLOCK_WAKE, need, screen->wake_s);
}

static void run_screen_ask(ev_out *out, uint64_t run_id, uint64_t first, uint64_t left) {
    run_output_wanted ask = {.run_id = run_id, .first = first, .count = RUN_OUTPUT_LINES_MAX,
                             .stream = RUN_SCREEN_STREAM};
    if (left < RUN_OUTPUT_LINES_MAX) ask.count = left & UINT32_MAX;
    (void)run_screen_emit_ask(out, &ask);
}

static bool run_screen_ask_more(const ev_view *view, const run_view *screen, ev_out *out) {
    uint64_t total = run_screen_total(screen, run_screen_read_outputs(view));
    uint64_t first = run_screen_ask_from(screen, total);
    if (first >= total) return false;
    run_screen_ask(out, run_screen_followed(screen), first, total - first);
    return true;
}

bool run_screen_ask_last(const ev_view *view, uint64_t run_id, ev_out *out) {
    uint64_t total = run_screen_total_of(run_screen_read_outputs(view), run_id);
    if (total == 0u) return false;
    run_screen_ask(out, run_id, total > RUN_OUTPUT_LINES_MAX ? total - RUN_OUTPUT_LINES_MAX : 0u, total);
    return true;
}

void run_screen_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = {.seconds = 0, .data_time = false};
    if (screen == NULL) return;
    if (run_screen_beats(run_screen_read_ledger(view))) need.seconds = RUN_SCREEN_BEAT_S;
    if (run_screen_ask_more(view, screen, out)) need.seconds = RUN_SCREEN_ASK_S;
    need = clockwake_least(need, run_screen_disk_need(screen));
    need = clockwake_least(need, run_screen_age_need(head->time_us, run_screen_read_issues(view)));
    (void)clockwake_after_tick(out, RUN_CLOCK_WAKE, need, event);
}

void run_screen_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)event;
    (void)clockwake_after_start(out, RUN_CLOCK_WAKE, run_screen_need_view(view, head->time_us));
}
