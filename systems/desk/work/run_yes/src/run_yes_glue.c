#include <string.h>

#include "systems/desk/work/run_yes/src/run_yes_internal.h"

static void run_yes_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_yes_wanted event;
    memcpy(&event, payload, sizeof event);
    run_yes_on_wanted(view, head, &event, out);
}

static void run_yes_state_thunk_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_yes_set event;
    memcpy(&event, payload, sizeof event);
    run_yes_state_on_set(state, head, &event);
}

static void run_yes_state_thunk_plan(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_plan_loaded event;
    memcpy(&event, payload, sizeof event);
    run_yes_state_on_plan(state, head, &event);
}

static void run_yes_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_run_started event;
    memcpy(&event, payload, sizeof event);
    run_yes_state_on_run_started(state, head, &event);
}

static void run_yes_state_thunk_run_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_ended event;
    memcpy(&event, payload, sizeof event);
    run_yes_state_on_run_ended(state, head, &event);
}

static void run_yes_state_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    work_yes_answered event;
    memcpy(&event, payload, sizeof event);
    run_yes_state_on_answered(state, head, &event);
}

static const ev_emit run_yes_wanted_emits[] = {
    {.kind = WORK_YES_ANSWERED, .most = 1, .entry = &work_yes_answered_entry},
};

static const ev_handler run_yes_handlers[] = {
    {.kind = WORK_YES_WANTED, .least = sizeof(work_yes_wanted), .entry = &work_yes_wanted_entry, .handle = run_yes_thunk_wanted,
     .emits = run_yes_wanted_emits, .emit_count = sizeof run_yes_wanted_emits / sizeof run_yes_wanted_emits[0]},
};

static const ev_fold run_yes_state_folds[] = {
    {.kind = WORK_RUN_YES_SET, .least = sizeof(work_run_yes_set), .entry = &work_run_yes_set_entry, .fold = run_yes_state_thunk_set},
    {.kind = WORK_PAGE_PLAN_LOADED, .least = sizeof(work_page_plan_loaded), .entry = &work_page_plan_loaded_entry, .fold = run_yes_state_thunk_plan},
    {.kind = WORK_PAGE_RUN_STARTED, .least = sizeof(work_page_run_started), .entry = &work_page_run_started_entry, .fold = run_yes_state_thunk_run_started},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended), .entry = &work_run_ended_entry, .fold = run_yes_state_thunk_run_ended},
    {.kind = WORK_YES_ANSWERED, .least = sizeof(work_yes_answered), .entry = &work_yes_answered_entry, .fold = run_yes_state_thunk_answered},
};

static const ev_selector run_yes_selectors[] = {
    {.name = "work.run_yes", .offset = 0, .bytes = sizeof(run_yes_state),
     .folds = run_yes_state_folds, .fold_count = sizeof run_yes_state_folds / sizeof run_yes_state_folds[0]},
};

static const ev_read run_yes_reads[] = {
    {.selector = "work.run_yes", .bytes = sizeof(run_yes_state)},
};

const ev_module run_yes_module = {
    .name = "work.run_yes",
    .handlers = run_yes_handlers,
    .handler_count = sizeof run_yes_handlers / sizeof run_yes_handlers[0],
    .reads = run_yes_reads,
    .read_count = sizeof run_yes_reads / sizeof run_yes_reads[0],
    .selectors = run_yes_selectors,
    .selector_count = sizeof run_yes_selectors / sizeof run_yes_selectors[0],
    .state_bytes = sizeof(run_yes_state),
};

const run_yes_state *run_yes_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_yes_state));
}

bool run_yes_emit_answered(ev_out *out, const work_yes_answered *event) {
    unsigned char *payload = ev_reserve(out, WORK_YES_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
