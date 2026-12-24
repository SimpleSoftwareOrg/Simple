#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"

static void page_run_thunk_plan(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_page_plan_loaded event;
    memcpy(&event, payload, sizeof event);
    page_run_on_plan(view, head, &event, out);
}

static void page_run_thunk_start_allowed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_site_start_allowed event;
    memcpy(&event, payload, sizeof event);
    page_run_on_start_allowed(view, head, &event, out);
}

static void page_run_thunk_answer(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pageread_done event;
    memcpy(&event, payload, sizeof event);
    page_run_on_answer(view, head, &event, out);
}

static void page_run_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    page_run_on_tick(view, head, &event, out);
}

static void page_run_thunk_stop_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_run_stop_wanted event;
    memcpy(&event, payload, sizeof event);
    page_run_on_stop_wanted(view, head, &event, out);
}

static void page_run_thunk_console_locked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_console_locked event;
    memcpy(&event, payload, sizeof event);
    page_run_on_console_locked(view, head, &event, out);
}

static void page_run_thunk_monitor_down(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_monitor_down event;
    memcpy(&event, payload, sizeof event);
    page_run_on_monitor_down(view, head, &event, out);
}

static void page_run_thunk_vm_event(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_vm_event event;
    memcpy(&event, payload, sizeof event);
    page_run_on_vm_event(view, head, &event, out);
}

static void page_run_thunk_looking_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_site_looking_set event;
    memcpy(&event, payload, sizeof event);
    page_run_on_looking_set(view, head, &event, out);
}

static void page_run_thunk_released(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_page_released event;
    memcpy(&event, payload, sizeof event);
    page_run_on_released(view, head, &event, out);
}

static void page_run_thunk_link_written(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_page_link_written event;
    memcpy(&event, payload, sizeof event);
    page_run_on_link_written(view, head, &event, out);
}

static void page_run_thunk_input_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_input_done event;
    memcpy(&event, payload, sizeof event);
    page_run_on_input_done(view, head, &event, out);
}

static void page_run_thunk_input_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_input_refused event;
    memcpy(&event, payload, sizeof event);
    page_run_on_input_refused(view, head, &event, out);
}

static void page_run_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    page_run_on_started(view, head, &event, out);
}

static void page_run_state_thunk_plan(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_plan_loaded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    page_run_state_on_plan(state, head, &event, tail);
}

static void page_run_state_thunk_page_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_run_started event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_page_started(state, head, &event);
}

static void page_run_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_started event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_run_started(state, head, &event);
}

static void page_run_state_thunk_moved(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_moved event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_moved(state, head, &event);
}

static void page_run_state_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_asked event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_asked(state, head, &event);
}

static void page_run_state_thunk_answer(void *state, const ev_head *head, const unsigned char *payload) {
    pageread_done event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_answer(state, head, &event);
}

static void page_run_state_thunk_run_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_ended event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_run_ended(state, head, &event);
}

static void page_run_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_tick(state, head, &event);
}

static void page_run_state_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_wake(state, head, &event);
}

static void page_run_state_thunk_release_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_release_wanted event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_release_wanted(state, head, &event);
}

static void page_run_state_thunk_link_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_link_wanted event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_link_wanted(state, head, &event);
}

static void page_run_state_thunk_released(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_released event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_released(state, head, &event);
}

static void page_run_state_thunk_link_written(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_link_written event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_link_written(state, head, &event);
}

static void page_run_state_thunk_restart(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    page_run_state_on_restart(state, head, &event);
}

static const ev_entry *const page_run_slots[] = {
    &work_guest_console_locked_entry,
    &work_guest_monitor_down_entry,
    &work_guest_vm_event_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &work_guest_input_done_entry,
    &work_guest_input_refused_entry,
    &work_guest_key_wanted_entry,
    &work_guest_click_wanted_entry,
};

static const ev_emit page_run_plan_emits[] = {
    {.kind = WORK_REJECTED, .most = 1, .entry = &work_rejected_entry},
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit page_run_start_allowed_emits[] = {
    {.kind = WORK_REJECTED, .most = 1, .entry = &work_rejected_entry},
    {.kind = WORK_PAGE_RUN_STARTED, .most = 1, .entry = &work_page_run_started_entry},
    {.kind = WORK_RUN_STARTED, .most = 1, .entry = &work_run_started_entry},
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit page_run_answer_emits[] = {
    {.kind = WORK_PAGE_ASKED, .most = 1, .entry = &work_page_asked_entry},
    {.kind = WORK_PAGE_MOVED, .most = 1, .entry = &work_page_moved_entry},
    {.kind = PAGE_RUN_SLOT_CLICK_WANTED, .most = 1, .entry = &work_guest_click_wanted_entry},
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit page_run_tick_emits[] = {
    {.kind = WORK_PAGE_ASKED, .most = 1, .entry = &work_page_asked_entry},
    {.kind = WORK_PAGE_MOVED, .most = 1, .entry = &work_page_moved_entry},
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit page_run_released_emits[] = {
    {.kind = WORK_PAGE_LINK_WANTED, .most = 1, .entry = &work_page_link_wanted_entry},
    {.kind = WORK_PAGE_MOVED, .most = 1, .entry = &work_page_moved_entry},
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit page_run_link_written_emits[] = {
    {.kind = WORK_PAGE_MOVED, .most = 1, .entry = &work_page_moved_entry},
    {.kind = PAGE_RUN_SLOT_KEY_WANTED, .most = 1, .entry = &work_guest_key_wanted_entry},
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit page_run_input_done_emits[] = {
    {.kind = WORK_PAGE_MOVED, .most = 1, .entry = &work_page_moved_entry},
    {.kind = WORK_PAGE_ASKED, .most = 1, .entry = &work_page_asked_entry},
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit page_run_vm_event_emits[] = {
    {.kind = WORK_PAGE_MOVED, .most = 1, .entry = &work_page_moved_entry},
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit page_run_halt_emits[] = {
    {.kind = WORK_PAGE_STOPPED, .most = 1, .entry = &work_page_stopped_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = WORK_PAGE_RELEASE_WANTED, .most = 1, .entry = &work_page_release_wanted_entry},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler page_run_handlers[] = {
    {.kind = WORK_PAGE_PLAN_LOADED, .least = sizeof(work_page_plan_loaded), .entry = &work_page_plan_loaded_entry,
     .handle = page_run_thunk_plan, .emits = page_run_plan_emits, .emit_count = 5},
    {.kind = WORK_SITE_START_ALLOWED, .least = sizeof(work_site_start_allowed), .entry = &work_site_start_allowed_entry,
     .handle = page_run_thunk_start_allowed, .emits = page_run_start_allowed_emits, .emit_count = 7},
    {.kind = WORK_PAGE_ANSWERED, .least = sizeof(pageread_done), .entry = &pageread_done_entry,
     .handle = page_run_thunk_answer, .emits = page_run_answer_emits, .emit_count = 7},
    {.kind = PAGE_RUN_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = page_run_thunk_tick, .emits = page_run_tick_emits, .emit_count = 6},
    {.kind = WORK_RUN_STOP_WANTED, .least = sizeof(work_run_stop_wanted), .entry = &work_run_stop_wanted_entry,
     .handle = page_run_thunk_stop_wanted, .emits = page_run_halt_emits, .emit_count = 4},
    {.kind = PAGE_RUN_SLOT_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked), .entry = &work_guest_console_locked_entry,
     .handle = page_run_thunk_console_locked, .emits = page_run_halt_emits, .emit_count = 4},
    {.kind = PAGE_RUN_SLOT_MONITOR_DOWN, .least = sizeof(work_guest_monitor_down), .entry = &work_guest_monitor_down_entry,
     .handle = page_run_thunk_monitor_down, .emits = page_run_halt_emits, .emit_count = 4},
    {.kind = PAGE_RUN_SLOT_VM_EVENT, .least = sizeof(work_guest_vm_event), .entry = &work_guest_vm_event_entry,
     .handle = page_run_thunk_vm_event, .emits = page_run_vm_event_emits, .emit_count = 5},
    {.kind = WORK_SITE_LOOKING_SET, .least = sizeof(work_site_looking_set), .entry = &work_site_looking_set_entry,
     .handle = page_run_thunk_looking_set, .emits = page_run_halt_emits, .emit_count = 4},
    {.kind = WORK_PAGE_RELEASED, .least = sizeof(work_page_released), .entry = &work_page_released_entry,
     .handle = page_run_thunk_released, .emits = page_run_released_emits, .emit_count = 6},
    {.kind = WORK_PAGE_LINK_WRITTEN, .least = sizeof(work_page_link_written), .entry = &work_page_link_written_entry,
     .handle = page_run_thunk_link_written, .emits = page_run_link_written_emits, .emit_count = 6},
    {.kind = PAGE_RUN_SLOT_INPUT_DONE, .least = sizeof(work_guest_input_done), .entry = &work_guest_input_done_entry,
     .handle = page_run_thunk_input_done, .emits = page_run_input_done_emits, .emit_count = 6},
    {.kind = PAGE_RUN_SLOT_INPUT_REFUSED, .least = sizeof(work_guest_input_refused), .entry = &work_guest_input_refused_entry,
     .handle = page_run_thunk_input_refused, .emits = page_run_halt_emits, .emit_count = 4},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = page_run_thunk_started, .emits = page_run_halt_emits, .emit_count = 4},
};

static const ev_fold page_run_state_folds[] = {
    {.kind = WORK_PAGE_PLAN_LOADED, .least = sizeof(work_page_plan_loaded), .entry = &work_page_plan_loaded_entry,
     .fold = page_run_state_thunk_plan},
    {.kind = WORK_PAGE_RUN_STARTED, .least = sizeof(work_page_run_started), .entry = &work_page_run_started_entry,
     .fold = page_run_state_thunk_page_started},
    {.kind = WORK_RUN_STARTED, .least = sizeof(work_run_started), .entry = &work_run_started_entry,
     .fold = page_run_state_thunk_run_started},
    {.kind = WORK_PAGE_MOVED, .least = sizeof(work_page_moved), .entry = &work_page_moved_entry,
     .fold = page_run_state_thunk_moved},
    {.kind = WORK_PAGE_ASKED, .least = sizeof(work_page_asked), .entry = &work_page_asked_entry,
     .fold = page_run_state_thunk_asked},
    {.kind = WORK_PAGE_ANSWERED, .least = sizeof(pageread_done), .entry = &pageread_done_entry,
     .fold = page_run_state_thunk_answer},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended), .entry = &work_run_ended_entry,
     .fold = page_run_state_thunk_run_ended},
    {.kind = PAGE_RUN_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = page_run_state_thunk_tick},
    {.kind = PAGE_RUN_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = page_run_state_thunk_wake},
    {.kind = WORK_PAGE_RELEASE_WANTED, .least = sizeof(work_page_release_wanted), .entry = &work_page_release_wanted_entry,
     .fold = page_run_state_thunk_release_wanted},
    {.kind = WORK_PAGE_RELEASED, .least = sizeof(work_page_released), .entry = &work_page_released_entry,
     .fold = page_run_state_thunk_released},
    {.kind = WORK_PAGE_LINK_WANTED, .least = sizeof(work_page_link_wanted), .entry = &work_page_link_wanted_entry,
     .fold = page_run_state_thunk_link_wanted},
    {.kind = WORK_PAGE_LINK_WRITTEN, .least = sizeof(work_page_link_written), .entry = &work_page_link_written_entry,
     .fold = page_run_state_thunk_link_written},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = page_run_state_thunk_restart},
};

static const ev_selector page_run_selectors[] = {
    {.name = "work.page_run", .offset = 0, .bytes = sizeof(page_run_state),
     .folds = page_run_state_folds, .fold_count = sizeof page_run_state_folds / sizeof page_run_state_folds[0]},
};

static const ev_read page_run_reads[] = {
    {.selector = "work.page_run", .bytes = sizeof(page_run_state)},
    {.selector = "work.run", .bytes = sizeof(run_state)},
    {.selector = "work.site_rest", .bytes = sizeof(site_rest_state)},
};

const ev_module page_run_module = {
    .name = "work.page_run",
    .handlers = page_run_handlers,
    .handler_count = sizeof page_run_handlers / sizeof page_run_handlers[0],
    .reads = page_run_reads,
    .read_count = sizeof page_run_reads / sizeof page_run_reads[0],
    .selectors = page_run_selectors,
    .selector_count = sizeof page_run_selectors / sizeof page_run_selectors[0],
    .slots = page_run_slots,
    .slot_count = sizeof page_run_slots / sizeof page_run_slots[0],
    .state_bytes = sizeof(page_run_state),
};

const page_run_state *page_run_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(page_run_state));
}

const run_state *page_run_read_run(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_state));
}

const site_rest_state *page_run_read_rest(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(site_rest_state));
}

bool page_run_emit_work_rejected(ev_out *out, const work_rejected *event) {
    unsigned char *payload = ev_reserve(out, WORK_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_run_started(ev_out *out, const work_page_run_started *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_RUN_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_run_started(ev_out *out, const work_run_started *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_asked(ev_out *out, const work_page_asked *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_moved(ev_out *out, const work_page_moved *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_MOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_stopped(ev_out *out, const work_page_stopped *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_STOPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_run_ended(ev_out *out, const work_run_ended *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_release_wanted(ev_out *out, const work_page_release_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_RELEASE_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_work_page_link_wanted(ev_out *out, const work_page_link_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_PAGE_LINK_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_guest_key_wanted(ev_out *out, const work_guest_key_wanted *event) {
    unsigned char *payload = ev_reserve(out, PAGE_RUN_SLOT_KEY_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool page_run_emit_guest_click_wanted(ev_out *out, const work_guest_click_wanted *event) {
    unsigned char *payload = ev_reserve(out, PAGE_RUN_SLOT_CLICK_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
