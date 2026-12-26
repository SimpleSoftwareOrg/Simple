#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/stepguard/src/stepguard_glue.h"

static void stepguard_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    stepguard_on_tick(view, head, &event, out);
}

static void stepguard_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    stepguard_on_started(view, head, &event, out);
}

static void stepguard_counts_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    stepguard_counts_on_tick(state, head, &event);
}

static void stepguard_counts_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    stepguard_counts_on_started(state, head, &event);
}

static void stepguard_counts_thunk_step_refused(void *state, const ev_head *head, const unsigned char *payload) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    stepguard_counts_on_step_refused(state, head, &event);
}

static void stepguard_counts_thunk_many(void *state, const ev_head *head, const unsigned char *payload) {
    stepguard_many event;
    memcpy(&event, payload, sizeof event);
    stepguard_counts_on_many(state, head, &event);
}

static void stepguard_counts_thunk_quiet(void *state, const ev_head *head, const unsigned char *payload) {
    stepguard_quiet event;
    memcpy(&event, payload, sizeof event);
    stepguard_counts_on_quiet(state, head, &event);
}

static void stepguard_counts_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    stepguard_counts_on_wake(state, head, &event);
}

static const ev_entry *const stepguard_slots[] = {&stepguard_many_entry, &stepguard_quiet_entry, &clock_tick_entry,
                                                  &clock_wake_entry};

static const ev_emit stepguard_tick_emits[] = {
    {.kind = STEPGUARD_SLOT_MANY, .most = 1, .entry = &stepguard_many_entry},
    {.kind = STEPGUARD_SLOT_QUIET, .most = 1, .entry = &stepguard_quiet_entry},
    {.kind = STEPGUARD_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit stepguard_started_emits[] = {
    {.kind = STEPGUARD_SLOT_MANY, .most = 1, .entry = &stepguard_many_entry},
    {.kind = STEPGUARD_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler stepguard_handlers[] = {
    {.kind = STEPGUARD_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = stepguard_thunk_tick, .emits = stepguard_tick_emits,
     .emit_count = sizeof stepguard_tick_emits / sizeof stepguard_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = stepguard_thunk_started, .emits = stepguard_started_emits,
     .emit_count = sizeof stepguard_started_emits / sizeof stepguard_started_emits[0]},
};

static const ev_fold stepguard_counts_folds[] = {
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = stepguard_counts_thunk_step_refused},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = stepguard_counts_thunk_started},
    {.kind = STEPGUARD_SLOT_MANY, .least = sizeof(stepguard_many), .entry = &stepguard_many_entry,
     .fold = stepguard_counts_thunk_many},
    {.kind = STEPGUARD_SLOT_QUIET, .least = sizeof(stepguard_quiet), .entry = &stepguard_quiet_entry,
     .fold = stepguard_counts_thunk_quiet},
    {.kind = STEPGUARD_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = stepguard_counts_thunk_tick},
    {.kind = STEPGUARD_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = stepguard_counts_thunk_wake},
};

static const ev_selector stepguard_selectors[] = {
    {.name = "stepguard.rule", .offset = offsetof(stepguard_state, rule), .bytes = sizeof(stepguard_rule)},
    {.name = "stepguard.counts", .offset = offsetof(stepguard_state, counts), .bytes = sizeof(stepguard_counts),
     .folds = stepguard_counts_folds, .fold_count = sizeof stepguard_counts_folds / sizeof stepguard_counts_folds[0]},
};

static const ev_read stepguard_reads[] = {
    {.selector = "stepguard.rule", .bytes = sizeof(stepguard_rule)},
    {.selector = "stepguard.counts", .bytes = sizeof(stepguard_counts)},
};

const ev_module stepguard_module = {
    .name = "stepguard.watch",
    .handlers = stepguard_handlers,
    .handler_count = sizeof stepguard_handlers / sizeof stepguard_handlers[0],
    .reads = stepguard_reads,
    .read_count = sizeof stepguard_reads / sizeof stepguard_reads[0],
    .selectors = stepguard_selectors,
    .selector_count = sizeof stepguard_selectors / sizeof stepguard_selectors[0],
    .slots = stepguard_slots,
    .slot_count = sizeof stepguard_slots / sizeof stepguard_slots[0],
    .state_bytes = sizeof(stepguard_state),
    .scratch_bytes = sizeof(stepguard_counts),
};

const stepguard_rule *stepguard_read_rule(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(stepguard_rule));
}

const stepguard_counts *stepguard_read_counts(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(stepguard_counts));
}

bool stepguard_emit_many(ev_out *out, const stepguard_many *event) {
    unsigned char *payload = ev_reserve(out, STEPGUARD_SLOT_MANY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool stepguard_emit_quiet(ev_out *out, const stepguard_quiet *event) {
    unsigned char *payload = ev_reserve(out, STEPGUARD_SLOT_QUIET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
