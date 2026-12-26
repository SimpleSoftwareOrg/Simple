#include <stddef.h>
#include <string.h>

#include "systems/desk/guest/console_lock/src/console_lock_glue.h"

static void console_lock_thunk_probed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    guest_console_probed event;
    memcpy(&event, payload, sizeof event);
    console_lock_on_probed(view, head, &event, out);
}

static void console_lock_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    guest_console_tick event;
    memcpy(&event, payload, sizeof event);
    console_lock_on_tick(view, head, &event, out);
}

static void console_lock_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    console_lock_on_clock_tick(view, head, &event, out);
}

static void console_lock_thunk_settings_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    guest_console_settings_set event;
    memcpy(&event, payload, sizeof event);
    console_lock_on_settings_set(view, head, &event, out);
}

static void console_lock_thunk_landmark_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    guest_console_landmark_set event;
    memcpy(&event, payload, sizeof event);
    console_lock_on_landmark_set(view, head, &event, out);
}

static void console_lock_thunk_landmark_checked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                                ev_out *out) {
    guest_console_landmark_checked event;
    memcpy(&event, payload, sizeof event);
    console_lock_on_landmark_checked(view, head, &event, out);
}

static void console_lock_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    console_lock_on_started(view, head, &event, out);
}

static void console_lock_state_thunk_probed(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_probed event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_probed(state, head, &event);
}

static void console_lock_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_tick event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_tick(state, head, &event);
}

static void console_lock_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_clock_tick(state, head, &event);
}

static void console_lock_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_clock_wake(state, head, &event);
}

static void console_lock_state_thunk_settings_set(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_settings_set event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_settings_set(state, head, &event);
}

static void console_lock_state_thunk_lm_set(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_landmark_set event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_lm_set(state, head, &event);
}

static void console_lock_state_thunk_lm_want(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_landmark_wanted event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_lm_want(state, head, &event);
}

static void console_lock_state_thunk_lm_check(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_landmark_checked event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_lm_check(state, head, &event);
}

static void console_lock_state_thunk_locked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_locked event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_locked(state, head, &event);
}

static void console_lock_state_thunk_unlocked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_unlocked event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_unlocked(state, head, &event);
}

static void console_lock_state_thunk_stop_requested(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_stop_requested event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_stop_requested(state, head, &event);
}

static void console_lock_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    console_lock_state_on_started(state, head, &event);
}

static const ev_emit console_lock_probed_emits[] = {
    {.kind = GUEST_CONSOLE_LOCKED, .most = 1, .entry = &guest_console_locked_entry},
    {.kind = GUEST_CONSOLE_LANDMARK_WANTED, .most = 1, .entry = &guest_console_landmark_wanted_entry},
    {.kind = GUEST_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit console_lock_tick_emits[] = {
    {.kind = GUEST_CONSOLE_LOCKED, .most = 1, .entry = &guest_console_locked_entry},
    {.kind = GUEST_CONSOLE_LANDMARK_WANTED, .most = 1, .entry = &guest_console_landmark_wanted_entry},
};

static const ev_emit console_lock_clock_tick_emits[] = {
    {.kind = GUEST_CONSOLE_LOCKED, .most = 1, .entry = &guest_console_locked_entry},
    {.kind = GUEST_CONSOLE_LANDMARK_WANTED, .most = 1, .entry = &guest_console_landmark_wanted_entry},
    {.kind = GUEST_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit console_lock_landmark_set_emits[] = {
    {.kind = GUEST_CONSOLE_LOCKED, .most = 1, .entry = &guest_console_locked_entry},
    {.kind = GUEST_CONSOLE_LANDMARK_WANTED, .most = 1, .entry = &guest_console_landmark_wanted_entry},
};

static const ev_emit console_lock_landmark_checked_emits[] = {
    {.kind = GUEST_CONSOLE_LANDMARK_WANTED, .most = 1, .entry = &guest_console_landmark_wanted_entry},
    {.kind = GUEST_CONSOLE_UNLOCKED, .most = 1, .entry = &guest_console_unlocked_entry},
    {.kind = GUEST_CONSOLE_STOP_REQUESTED, .most = 1, .entry = &guest_console_stop_requested_entry},
};

static const ev_emit console_lock_started_emits[] = {
    {.kind = GUEST_CONSOLE_LOCKED, .most = 1, .entry = &guest_console_locked_entry},
};

static const ev_handler console_lock_handlers[] = {
    {.kind = GUEST_CONSOLE_PROBED, .least = sizeof(guest_console_probed),
     .entry = &guest_console_probed_entry, .handle = console_lock_thunk_probed,
     .emits = console_lock_probed_emits,
     .emit_count = sizeof console_lock_probed_emits / sizeof console_lock_probed_emits[0]},
    {.kind = GUEST_CONSOLE_TICK, .least = sizeof(guest_console_tick),
     .entry = &guest_console_tick_entry, .handle = console_lock_thunk_tick,
     .emits = console_lock_tick_emits,
     .emit_count = sizeof console_lock_tick_emits / sizeof console_lock_tick_emits[0]},
    {.kind = GUEST_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .handle = console_lock_thunk_clock_tick,
     .emits = console_lock_clock_tick_emits,
     .emit_count = sizeof console_lock_clock_tick_emits / sizeof console_lock_clock_tick_emits[0]},
    {.kind = GUEST_CONSOLE_SETTINGS_SET, .least = sizeof(guest_console_settings_set),
     .entry = &guest_console_settings_set_entry, .handle = console_lock_thunk_settings_set,
     .emits = NULL, .emit_count = 0},
    {.kind = GUEST_CONSOLE_LANDMARK_SET, .least = sizeof(guest_console_landmark_set),
     .entry = &guest_console_landmark_set_entry, .handle = console_lock_thunk_landmark_set,
     .emits = console_lock_landmark_set_emits,
     .emit_count = sizeof console_lock_landmark_set_emits / sizeof console_lock_landmark_set_emits[0]},
    {.kind = GUEST_CONSOLE_LANDMARK_CHECKED, .least = sizeof(guest_console_landmark_checked),
     .entry = &guest_console_landmark_checked_entry, .handle = console_lock_thunk_landmark_checked,
     .emits = console_lock_landmark_checked_emits,
     .emit_count = sizeof console_lock_landmark_checked_emits / sizeof console_lock_landmark_checked_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .handle = console_lock_thunk_started,
     .emits = console_lock_started_emits,
     .emit_count = sizeof console_lock_started_emits / sizeof console_lock_started_emits[0]},
};

static const ev_fold console_lock_state_folds[] = {
    {.kind = GUEST_CONSOLE_PROBED, .least = sizeof(guest_console_probed),
     .entry = &guest_console_probed_entry, .fold = console_lock_state_thunk_probed},
    {.kind = GUEST_CONSOLE_TICK, .least = sizeof(guest_console_tick),
     .entry = &guest_console_tick_entry, .fold = console_lock_state_thunk_tick},
    {.kind = GUEST_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = console_lock_state_thunk_clock_tick},
    {.kind = GUEST_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = console_lock_state_thunk_clock_wake},
    {.kind = GUEST_CONSOLE_SETTINGS_SET, .least = sizeof(guest_console_settings_set),
     .entry = &guest_console_settings_set_entry, .fold = console_lock_state_thunk_settings_set},
    {.kind = GUEST_CONSOLE_LANDMARK_SET, .least = sizeof(guest_console_landmark_set),
     .entry = &guest_console_landmark_set_entry, .fold = console_lock_state_thunk_lm_set},
    {.kind = GUEST_CONSOLE_LANDMARK_WANTED, .least = sizeof(guest_console_landmark_wanted),
     .entry = &guest_console_landmark_wanted_entry, .fold = console_lock_state_thunk_lm_want},
    {.kind = GUEST_CONSOLE_LANDMARK_CHECKED, .least = sizeof(guest_console_landmark_checked),
     .entry = &guest_console_landmark_checked_entry, .fold = console_lock_state_thunk_lm_check},
    {.kind = GUEST_CONSOLE_LOCKED, .least = sizeof(guest_console_locked),
     .entry = &guest_console_locked_entry, .fold = console_lock_state_thunk_locked},
    {.kind = GUEST_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked),
     .entry = &guest_console_unlocked_entry, .fold = console_lock_state_thunk_unlocked},
    {.kind = GUEST_CONSOLE_STOP_REQUESTED, .least = sizeof(guest_console_stop_requested),
     .entry = &guest_console_stop_requested_entry, .fold = console_lock_state_thunk_stop_requested},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .fold = console_lock_state_thunk_started},
};

static const ev_selector console_lock_selectors[] = {
    {.name = "guest.console_lock", .offset = 0, .bytes = sizeof(console_lock_state),
     .folds = console_lock_state_folds,
     .fold_count = sizeof console_lock_state_folds / sizeof console_lock_state_folds[0]},
};

static const ev_read console_lock_reads[] = {
    {.selector = "guest.console_lock", .bytes = sizeof(console_lock_state)},
};

const ev_module console_lock_module = {
    .name = "guest.console_lock",
    .handlers = console_lock_handlers,
    .handler_count = sizeof console_lock_handlers / sizeof console_lock_handlers[0],
    .reads = console_lock_reads,
    .read_count = sizeof console_lock_reads / sizeof console_lock_reads[0],
    .selectors = console_lock_selectors,
    .selector_count = sizeof console_lock_selectors / sizeof console_lock_selectors[0],
    .state_bytes = sizeof(console_lock_state),
};

const console_lock_state *console_lock_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(console_lock_state));
}

bool console_lock_emit_locked(ev_out *out, const guest_console_locked *event) {
    unsigned char *payload = ev_reserve(out, GUEST_CONSOLE_LOCKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool console_lock_emit_unlocked(ev_out *out, const guest_console_unlocked *event) {
    unsigned char *payload = ev_reserve(out, GUEST_CONSOLE_UNLOCKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool console_lock_emit_landmark_wanted(ev_out *out, const guest_console_landmark_wanted *event) {
    unsigned char *payload = ev_reserve(out, GUEST_CONSOLE_LANDMARK_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool console_lock_emit_stop_requested(ev_out *out, const guest_console_stop_requested *event) {
    unsigned char *payload = ev_reserve(out, GUEST_CONSOLE_STOP_REQUESTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
