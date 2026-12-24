#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"
#include "systems/desk/work/run_rules/run_rules.h"

static const page_run_state *page_run_active(const ev_view *view) {
    const page_run_state *state = page_run_read_state(view);
    return state != NULL && state->active != 0u ? state : NULL;
}

static const page_run_state *page_run_busy(const ev_view *view) {
    const page_run_state *state = page_run_read_state(view);
    return state != NULL && (state->active != 0u || state->ending != 0u) ? state : NULL;
}

static void page_run_go_on(const page_run_state *state, int64_t time_us, const page_run_next *next, ev_out *out) {
    clockwake_need need = {.seconds = 1u, .data_time = false};
    page_run_who who = page_run_who_runs(state, time_us);
    page_run_carry_out(&who, next, out);
    if (page_run_wants_wake(next)) {
        (void)clockwake_after_step(out, PAGE_RUN_SLOT_CLOCK_WAKE, need, state->wake_s);
    }
}

void page_run_halt(const ev_view *view, uint8_t why, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    page_run_next stop = page_run_stop_for(why);
    if (state != NULL) {
        page_run_go_on(state, 0, &stop, out);
    }
}

void page_run_on_answer(const ev_view *view, const ev_head *head, const pageread_done *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    if (state == NULL || event->request_num < state->first_num) {
        return;
    }
    page_run_next next = page_run_after_answer(state, event);
    page_run_go_on(state, head->time_us, &next, out);
}

void page_run_on_released(const ev_view *view, const ev_head *head, const work_page_released *event, ev_out *out) {
    const page_run_state *state = page_run_busy(view);
    if (state == NULL) {
        return;
    }
    if (state->ending != 0u) {
        page_run_next settled = {.verb = PAGE_RUN_SETTLED, .step_index = state->step_index};
        if (event->request_num == state->open_num && event->run_id == state->run_id) {
            page_run_go_on(state, head->time_us, &settled, out);
        }
        return;
    }
    if (event->request_num >= state->first_num) {
        page_run_next next = page_run_after_release(state, event);
        page_run_go_on(state, head->time_us, &next, out);
    }
}

void page_run_on_link_written(const ev_view *view, const ev_head *head, const work_page_link_written *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    if (state != NULL && event->request_num >= state->first_num) {
        page_run_next next = page_run_after_link(state, event);
        page_run_go_on(state, head->time_us, &next, out);
    }
}

void page_run_on_input_done(const ev_view *view, const ev_head *head, const work_guest_input_done *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    (void)event;
    if (state != NULL) {
        page_run_next next = page_run_after_act(state);
        page_run_go_on(state, head->time_us, &next, out);
    }
}

void page_run_on_input_refused(const ev_view *view, const ev_head *head, const work_guest_input_refused *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    if (state != NULL) {
        page_run_next stop = page_run_stop_with(WORK_PAGE_WHY_NOT_TAKEN, event->reason & UINT8_MAX);
        page_run_go_on(state, head->time_us, &stop, out);
    }
}

void page_run_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const page_run_state *state = page_run_busy(view);
    clockwake_need need = {.seconds = 1u, .data_time = false};
    if (state == NULL) {
        return;
    }
    page_run_who who = page_run_who_runs(state, head->time_us);
    page_run_next next = page_run_after_tick(state, run_clock_delta(state->tick_fresh, event->missed));
    page_run_carry_out(&who, &next, out);
    if (page_run_wants_wake(&next)) {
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
    const page_run_state *state = page_run_busy(view);
    if (state == NULL || event->kind < GUEST_VM_STOP || event->kind > GUEST_VM_MAX) {
        return;
    }
    if (state->ending != 0u) {
        page_run_next settled = {.verb = PAGE_RUN_SETTLED, .step_index = state->step_index};
        page_run_go_on(state, head->time_us, &settled, out);
        return;
    }
    page_run_halt(view, WORK_PAGE_WHY_GUEST_GONE, out);
}

static bool page_run_loses_release(const page_run_state *state, const work_site_looking_set *event) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_key(state->site_id, site_key);
    if (memcmp(event->site_key, site_key, sizeof site_key) != 0) {
        return false;
    }
    return event->released == 0u ||
           (event->sender == WORK_SENT_BY_HOST && memcmp(event->site_hash, state->active_site_hash, WORK_HASH_BYTES) != 0);
}

void page_run_on_looking_set(const ev_view *view, const ev_head *head, const work_site_looking_set *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    (void)head;
    if (state != NULL && page_run_loses_release(state, event)) {
        page_run_halt(view, WORK_PAGE_WHY_JOB, out);
    }
}

void page_run_on_yes_set(const ev_view *view, const ev_head *head, const work_run_yes_set *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    if (state != NULL && event->given == 0u && page_run_acts(state)) {
        page_run_next stop = page_run_stop_with(WORK_PAGE_WHY_JOB, WORK_YES_WHY_TAKEN_BACK);
        page_run_go_on(state, head->time_us, &stop, out);
    }
}

void page_run_on_yes_answered(const ev_view *view, const ev_head *head, const work_yes_answered *event, ev_out *out) {
    const page_run_state *state = page_run_active(view);
    if (state != NULL && event->run_id == state->run_id && event->request_num >= state->first_num) {
        page_run_next next = page_run_after_yes_answer(state, event);
        page_run_go_on(state, head->time_us, &next, out);
    }
}

void page_run_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const page_run_state *state = page_run_busy(view);
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)event;
    if (state == NULL) {
        return;
    }
    page_run_who who = page_run_who_runs(state, head->time_us);
    page_run_next next = page_run_stop_for(WORK_PAGE_WHY_RESTART);
    if (state->ending != 0u) {
        next = page_run_go(PAGE_RUN_LET_GO, WORK_PAGE_STATE_RELEASES, state);
    }
    page_run_carry_out(&who, &next, out);
    (void)clockwake_after_start(out, PAGE_RUN_SLOT_CLOCK_WAKE, need);
}
