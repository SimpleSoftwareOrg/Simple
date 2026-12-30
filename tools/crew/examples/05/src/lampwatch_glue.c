#include <stddef.h>
#include <string.h>

#include "tools/crew/examples/05/src/lampwatch_glue.h"

static void lampwatch_thunk_turned(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    lamp_turned event;
    memcpy(&event, payload, sizeof event);
    lampwatch_on_turned(view, head, &event, out);
}

static void lampwatch_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    lampwatch_on_tick(view, head, &event, out);
}

static void lampwatch_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    lampwatch_on_started(view, head, &event, out);
}

static void lampwatch_wait_thunk_turned(void *state, const ev_head *head, const unsigned char *payload) {
    (void)payload;
    lampwatch_wait_on_turned(state, head);
}

static void lampwatch_wait_thunk_quiet(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    (void)payload;
    lampwatch_wait_on_quiet(state);
}

static void lampwatch_wait_thunk_look(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    (void)payload;
    lampwatch_wait_on_look(state);
}

static void lampwatch_wait_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    lampwatch_wait_on_wake(state, &event);
}

static const ev_emit lampwatch_wake_emits[] = {{.kind = LAMP_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}};

static const ev_emit lampwatch_tick_emits[] = {
    {.kind = LAMP_QUIET, .most = 1, .entry = &lamp_quiet_entry},
    {.kind = LAMP_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler lampwatch_handlers[] = {
    {.kind = LAMP_TURNED, .least = sizeof(lamp_turned), .entry = &lamp_turned_entry, .handle = lampwatch_thunk_turned,
     .emits = lampwatch_wake_emits, .emit_count = sizeof lampwatch_wake_emits / sizeof lampwatch_wake_emits[0]},
    {.kind = LAMP_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = lampwatch_thunk_tick,
     .emits = lampwatch_tick_emits, .emit_count = sizeof lampwatch_tick_emits / sizeof lampwatch_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = lampwatch_thunk_started,
     .emits = lampwatch_wake_emits, .emit_count = sizeof lampwatch_wake_emits / sizeof lampwatch_wake_emits[0]},
};

static const ev_fold lampwatch_wait_folds[] = {
    {.kind = LAMP_TURNED, .least = sizeof(lamp_turned), .entry = &lamp_turned_entry, .fold = lampwatch_wait_thunk_turned},
    {.kind = LAMP_QUIET, .least = sizeof(lamp_quiet), .entry = &lamp_quiet_entry, .fold = lampwatch_wait_thunk_quiet},
    {.kind = LAMP_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = lampwatch_wait_thunk_look},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = lampwatch_wait_thunk_look},
    {.kind = LAMP_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = lampwatch_wait_thunk_wake},
};

static const ev_selector lampwatch_selectors[] = {
    {.name = "lamp.wait", .offset = 0, .bytes = sizeof(lampwatch_wait), .folds = lampwatch_wait_folds,
     .fold_count = sizeof lampwatch_wait_folds / sizeof lampwatch_wait_folds[0]},
};

static const ev_read lampwatch_reads[] = {{.selector = "lamp.wait", .bytes = sizeof(lampwatch_wait)}};

const ev_module lampwatch_module = {
    .name = "lamp.watch",
    .handlers = lampwatch_handlers,
    .handler_count = sizeof lampwatch_handlers / sizeof lampwatch_handlers[0],
    .reads = lampwatch_reads,
    .read_count = sizeof lampwatch_reads / sizeof lampwatch_reads[0],
    .selectors = lampwatch_selectors,
    .selector_count = sizeof lampwatch_selectors / sizeof lampwatch_selectors[0],
    .state_bytes = sizeof(lampwatch_wait),
};

const lampwatch_wait *lampwatch_read_wait(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(lampwatch_wait));
}

bool lampwatch_emit_quiet(ev_out *out, const lamp_quiet *event) {
    unsigned char *payload = ev_reserve(out, LAMP_QUIET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
