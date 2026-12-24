#include <string.h>

#include "systems/desk/work/site_rest/src/site_rest_internal.h"

static void site_rest_thunk_run_wanted(const ev_view *view, const ev_head *head,
                                       const unsigned char *payload, ev_out *out) {
    work_run_wanted event;
    memcpy(&event, payload, sizeof event);
    site_rest_on_run_wanted(view, head, &event, out);
}

static void site_rest_thunk_run_ended(const ev_view *view, const ev_head *head,
                                      const unsigned char *payload, ev_out *out) {
    work_run_ended event;
    memcpy(&event, payload, sizeof event);
    site_rest_on_run_ended(view, head, &event, out);
}

static void site_rest_thunk_readback_ended(const ev_view *view, const ev_head *head,
                                           const unsigned char *payload, ev_out *out) {
    work_readback_ended event;
    memcpy(&event, payload, sizeof event);
    site_rest_on_readback_ended(view, head, &event, out);
}

static void site_rest_thunk_site_cleared(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    work_site_cleared event;
    memcpy(&event, payload, sizeof event);
    site_rest_on_site_cleared(view, head, &event, out);
}

static void site_rest_state_thunk_run_started(void *state, const ev_head *head,
                                              const unsigned char *payload) {
    work_run_started event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_run_started(state, head, &event);
}

static void site_rest_state_thunk_run_ended(void *state, const ev_head *head,
                                            const unsigned char *payload) {
    work_run_ended event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_run_ended(state, head, &event);
}

static void site_rest_state_thunk_readback_ended(void *state, const ev_head *head,
                                                 const unsigned char *payload) {
    work_readback_ended event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_readback_ended(state, head, &event);
}

static void site_rest_state_thunk_tick(void *state, const ev_head *head,
                                       const unsigned char *payload) {
    work_tick event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_tick(state, head, &event);
}

static void site_rest_state_thunk_clock_tick(void *state, const ev_head *head,
                                             const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_clock_tick(state, head, &event);
}

static void site_rest_state_thunk_rest_set(void *state, const ev_head *head,
                                           const unsigned char *payload) {
    work_site_rest_set event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_rest_set(state, head, &event);
}

static void site_rest_state_thunk_hours_set(void *state, const ev_head *head,
                                            const unsigned char *payload) {
    work_site_hours_set event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_hours_set(state, head, &event);
}

static void site_rest_state_thunk_person_needed(void *state, const ev_head *head,
                                                const unsigned char *payload) {
    work_person_needed event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_person_needed(state, head, &event);
}

static void site_rest_state_thunk_site_cleared(void *state, const ev_head *head,
                                               const unsigned char *payload) {
    work_site_cleared event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_site_cleared(state, head, &event);
}

static void site_rest_state_thunk_enabled_set(void *state, const ev_head *head,
                                              const unsigned char *payload) {
    work_site_enabled_set event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_enabled_set(state, head, &event);
}

static void site_rest_state_thunk_rested(void *state, const ev_head *head,
                                         const unsigned char *payload) {
    work_site_rested event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_rested(state, head, &event);
}

static void site_rest_state_thunk_looking_set(void *state, const ev_head *head,
                                              const unsigned char *payload) {
    work_site_looking_set event;
    memcpy(&event, payload, sizeof event);
    site_rest_state_on_looking_set(state, head, &event);
}

static const ev_emit site_rest_run_wanted_emits[] = {
    {.kind = WORK_SITE_START_REFUSED, .most = 1, .entry = &work_site_start_refused_entry},
    {.kind = WORK_SITE_START_ALLOWED, .most = 1, .entry = &work_site_start_allowed_entry},
};

static const ev_emit site_rest_run_ended_emits[] = {
    {.kind = WORK_PERSON_NEEDED, .most = 1, .entry = &work_person_needed_entry},
};

static const ev_emit site_rest_readback_ended_emits[] = {
    {.kind = WORK_PERSON_NEEDED, .most = 1, .entry = &work_person_needed_entry},
};

static const ev_emit site_rest_site_cleared_emits[] = {
    {.kind = WORK_SITE_CLEAR_REFUSED, .most = 1, .entry = &work_site_clear_refused_entry},
};

static const ev_handler site_rest_handlers[] = {
    {.kind = WORK_RUN_WANTED, .least = sizeof(work_run_wanted),
     .entry = &work_run_wanted_entry, .handle = site_rest_thunk_run_wanted,
     .emits = site_rest_run_wanted_emits,
     .emit_count = sizeof site_rest_run_wanted_emits / sizeof site_rest_run_wanted_emits[0]},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended),
     .entry = &work_run_ended_entry, .handle = site_rest_thunk_run_ended,
     .emits = site_rest_run_ended_emits,
     .emit_count = sizeof site_rest_run_ended_emits / sizeof site_rest_run_ended_emits[0]},
    {.kind = WORK_READBACK_ENDED, .least = sizeof(work_readback_ended),
     .entry = &work_readback_ended_entry, .handle = site_rest_thunk_readback_ended,
     .emits = site_rest_readback_ended_emits,
     .emit_count = sizeof site_rest_readback_ended_emits / sizeof site_rest_readback_ended_emits[0]},
    {.kind = WORK_SITE_CLEARED, .least = sizeof(work_site_cleared),
     .entry = &work_site_cleared_entry, .handle = site_rest_thunk_site_cleared,
     .emits = site_rest_site_cleared_emits,
     .emit_count = sizeof site_rest_site_cleared_emits / sizeof site_rest_site_cleared_emits[0]},
};

static const ev_entry *const site_rest_slots[] = {
    &clock_tick_entry,
};

static const ev_fold site_rest_state_folds[] = {
    {.kind = WORK_RUN_STARTED, .least = sizeof(work_run_started),
     .entry = &work_run_started_entry, .fold = site_rest_state_thunk_run_started},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended),
     .entry = &work_run_ended_entry, .fold = site_rest_state_thunk_run_ended},
    {.kind = WORK_READBACK_ENDED, .least = sizeof(work_readback_ended),
     .entry = &work_readback_ended_entry, .fold = site_rest_state_thunk_readback_ended},
    {.kind = WORK_TICK, .least = sizeof(work_tick),
     .entry = &work_tick_entry, .fold = site_rest_state_thunk_tick},
    {.kind = SITE_REST_SLOT_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = site_rest_state_thunk_clock_tick},
    {.kind = WORK_SITE_REST_SET, .least = sizeof(work_site_rest_set),
     .entry = &work_site_rest_set_entry, .fold = site_rest_state_thunk_rest_set},
    {.kind = WORK_SITE_HOURS_SET, .least = sizeof(work_site_hours_set),
     .entry = &work_site_hours_set_entry, .fold = site_rest_state_thunk_hours_set},
    {.kind = WORK_PERSON_NEEDED, .least = sizeof(work_person_needed),
     .entry = &work_person_needed_entry, .fold = site_rest_state_thunk_person_needed},
    {.kind = WORK_SITE_CLEARED, .least = sizeof(work_site_cleared),
     .entry = &work_site_cleared_entry, .fold = site_rest_state_thunk_site_cleared},
    {.kind = WORK_SITE_ENABLED_SET, .least = sizeof(work_site_enabled_set),
     .entry = &work_site_enabled_set_entry, .fold = site_rest_state_thunk_enabled_set},
    {.kind = WORK_SITE_RESTED, .least = sizeof(work_site_rested),
     .entry = &work_site_rested_entry, .fold = site_rest_state_thunk_rested},
    {.kind = WORK_SITE_LOOKING_SET, .least = sizeof(work_site_looking_set),
     .entry = &work_site_looking_set_entry, .fold = site_rest_state_thunk_looking_set},
};

static const ev_selector site_rest_selectors[] = {
    {.name = "work.site_rest", .offset = 0, .bytes = sizeof(site_rest_state),
     .folds = site_rest_state_folds,
     .fold_count = sizeof site_rest_state_folds / sizeof site_rest_state_folds[0]},
};

static const ev_read site_rest_reads[] = {
    {.selector = "work.site_rest", .bytes = sizeof(site_rest_state)},
};

const ev_module site_rest_module = {
    .name = "work.site_rest",
    .handlers = site_rest_handlers,
    .handler_count = sizeof site_rest_handlers / sizeof site_rest_handlers[0],
    .reads = site_rest_reads,
    .read_count = sizeof site_rest_reads / sizeof site_rest_reads[0],
    .selectors = site_rest_selectors,
    .selector_count = sizeof site_rest_selectors / sizeof site_rest_selectors[0],
    .slots = site_rest_slots,
    .slot_count = sizeof site_rest_slots / sizeof site_rest_slots[0],
    .state_bytes = sizeof(site_rest_state),
};

const site_rest_state *site_rest_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(site_rest_state));
}

bool site_rest_emit_work_person_needed(ev_out *out, const work_person_needed *event) {
    unsigned char *payload = ev_reserve(out, WORK_PERSON_NEEDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool site_rest_emit_work_site_clear_refused(ev_out *out, const work_site_clear_refused *event) {
    unsigned char *payload = ev_reserve(out, WORK_SITE_CLEAR_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool site_rest_emit_work_site_start_refused(ev_out *out, const work_site_start_refused *event) {
    unsigned char *payload = ev_reserve(out, WORK_SITE_START_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool site_rest_emit_start_allowed(ev_out *out, const work_site_start_allowed *event) {
    unsigned char *payload = ev_reserve(out, WORK_SITE_START_ALLOWED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
