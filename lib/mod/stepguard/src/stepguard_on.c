#include <stdint.h>

#include "lib/mod/stepguard/src/stepguard_glue.h"

static const clockwake_need look = {.seconds = STEPGUARD_LOOK_S, .data_time = false};

static uint32_t limit_of(const stepguard_rule *rule) {
    return rule->limit == 0 || rule->limit > STEPGUARD_LIMIT_MAX ? STEPGUARD_LIMIT : rule->limit;
}

static stepguard_slot window_of(const stepguard_counts *counts) {
    stepguard_slot window = counts->fresh;
    for (uint32_t index = 0; index < STEPGUARD_SLOTS; index++) {
        if (counts->slots[index].count == 0) continue;
        window.first_us = counts->slots[index].first_us;
        stepguard_slot_add(&window, &counts->slots[index]);
    }
    return window;
}

static void report_many(const ev_view *view, const stepguard_rule *rule, const stepguard_counts *counts, ev_out *out) {
    stepguard_slot window = window_of(counts);
    uint32_t index = stepguard_row_worst(&window);
    const stepguard_row *worst = &counts->rows[index];
    stepguard_many many = {.since_us = window.first_us, .count = window.count, .reason = worst->reason,
                           .module = worst->module, .kind = worst->kind, .emit_kind = worst->emit_kind,
                           .of_kind = window.by_row[index], .system = ev_view_system(view)};
    if (counts->told != 0 || window.count < limit_of(rule)) return;
    (void)stepguard_emit_many(out, &many);
}

static void report_quiet(const ev_view *view, const stepguard_counts *counts, ev_out *out) {
    stepguard_quiet quiet = {.last_us = counts->last_us, .count = counts->episode, .system = ev_view_system(view)};
    if (counts->told == 0 || counts->calm_s != 0) return;
    (void)stepguard_emit_quiet(out, &quiet);
}

void stepguard_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const stepguard_rule *rule = stepguard_read_rule(view);
    const stepguard_counts *before = stepguard_read_counts(view);
    uint32_t bytes = 0;
    stepguard_counts *counts = ev_scratch(out, &bytes);
    if (rule == NULL || before == NULL || bytes < sizeof *counts) return;
    *counts = *before;
    stepguard_counts_on_tick(counts, head, event);
    report_many(view, rule, counts, out);
    report_quiet(view, counts, out);
    (void)clockwake_after_tick(out, STEPGUARD_SLOT_WAKE, look, event);
}

void stepguard_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const stepguard_rule *rule = stepguard_read_rule(view);
    const stepguard_counts *counts = stepguard_read_counts(view);
    (void)head;
    (void)event;
    if (rule == NULL || counts == NULL) return;
    report_many(view, rule, counts, out);
    (void)clockwake_after_start(out, STEPGUARD_SLOT_WAKE, look);
}
