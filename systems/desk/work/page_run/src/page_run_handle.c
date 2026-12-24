#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"
#include "systems/desk/work/run_rules/run_rules.h"

static const page_run_state *page_run_active(const ev_view *view) {
    const page_run_state *state = page_run_read_state(view);
    return state != NULL && state->active != 0u ? state : NULL;
}

static void page_run_halt(const ev_view *view, uint8_t why, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    if (state == NULL) {
        return;
    }
    page_run_who who = page_run_who_runs(state);
    page_run_next stop = page_run_stop_for(why);
    page_run_carry_out(&who, &stop, out);
}

static bool page_run_goes_on(const page_run_next *next) {
    return next->verb != PAGE_RUN_STOP && next->verb != PAGE_RUN_FINISH;
}

void page_run_on_answer(const ev_view *view, const ev_head *head, const pageread_done *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)head;
    if (state == NULL || event->request_num < state->first_num) {
        return;
    }
    page_run_who who = page_run_who_runs(state);
    page_run_next next = page_run_after_answer(state, event);
    page_run_carry_out(&who, &next, out);
    if (page_run_goes_on(&next)) {
        (void)clockwake_after_step(out, PAGE_RUN_SLOT_CLOCK_WAKE, need, state->wake_s);
    }
}

void page_run_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)head;
    if (state == NULL) {
        return;
    }
    page_run_who who = page_run_who_runs(state);
    page_run_next next = page_run_after_tick(state, run_clock_delta(state->tick_fresh, event->missed));
    page_run_carry_out(&who, &next, out);
    if (page_run_goes_on(&next)) {
        (void)clockwake_after_tick(out, PAGE_RUN_SLOT_CLOCK_WAKE, need, event);
    }
}

static bool page_run_stop_is_mine(const page_run_state *state, const work_run_stop_wanted *event) {
    static const uint8_t no_job[WORK_JOB_ID_BYTES] = {0};
    if (event->run_id != 0u && event->run_id != state->run_id) {
        return false;
    }
    return memcmp(event->job_id, no_job, sizeof no_job) == 0 || memcmp(event->job_id, state->job_id, sizeof no_job) == 0;
}

void page_run_on_stop_wanted(const ev_view *view, const ev_head *head, const work_run_stop_wanted *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    (void)head;
    if (state != NULL && page_run_stop_is_mine(state, event)) {
        page_run_halt(view, WORK_PAGE_WHY_STOP_WANTED, out);
    }
}

void page_run_on_console_locked(const ev_view *view, const ev_head *head, const work_guest_console_locked *event, ev_out *out) {
    (void)head;
    (void)event;
    page_run_halt(view, WORK_PAGE_WHY_PERSON, out);
}

void page_run_on_monitor_down(const ev_view *view, const ev_head *head, const work_guest_monitor_down *event, ev_out *out) {
    (void)head;
    (void)event;
    page_run_halt(view, WORK_PAGE_WHY_MONITOR_DOWN, out);
}

void page_run_on_vm_event(const ev_view *view, const ev_head *head, const work_guest_vm_event *event, ev_out *out) {
    (void)head;
    if (event->kind >= GUEST_VM_STOP && event->kind <= GUEST_VM_MAX) {
        page_run_halt(view, WORK_PAGE_WHY_GUEST_GONE, out);
    }
}

void page_run_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)head;
    (void)event;
    page_run_halt(view, WORK_PAGE_WHY_RESTART, out);
}
