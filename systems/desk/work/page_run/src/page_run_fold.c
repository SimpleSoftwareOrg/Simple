#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"
#include "systems/desk/work/run_rules/run_rules.h"

void page_run_state_on_plan(page_run_state *state, const ev_head *head, const work_page_plan_loaded *event, ev_bytes tail) {
    (void)head;
    if (!run_page_plan_ok(event, tail)) {
        return;
    }
    memcpy(state->plan_hash, event->plan_hash, sizeof state->plan_hash);
    memcpy(state->site_hash, event->site_hash, sizeof state->site_hash);
    memcpy(state->screen_controls, event->screen_controls, sizeof state->screen_controls);
    memset(state->steps, 0, sizeof state->steps);
    memcpy(state->steps, tail.bytes, tail.len);
    state->step_count = event->step_count;
    state->screen_count = event->screen_count;
    state->job = event->job;
    state->own_test = event->own_test;
    state->has_plan = 1u;
}

void page_run_state_on_page_started(page_run_state *state, const ev_head *head, const work_page_run_started *event) {
    (void)head;
    memcpy(state->active_plan_hash, event->plan_hash, sizeof state->active_plan_hash);
    memcpy(state->active_site_hash, event->site_hash, sizeof state->active_site_hash);
    state->run_id = event->run_id;
    state->site_id = event->site_id;
    state->active = 1u;
    state->first_num = state->last_num + 1u;
    state->open_num = 0u;
    state->step_index = 0u;
    state->page_state = WORK_PAGE_STATE_IDLE;
    state->part = 0u;
    state->last_outcome = 0u;
}

void page_run_state_on_run_started(page_run_state *state, const ev_head *head, const work_run_started *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) {
        return;
    }
    memcpy(state->job_id, event->job_id, sizeof state->job_id);
    memcpy(state->pub_id, event->pub_id, sizeof state->pub_id);
}

static void page_run_enter(page_run_state *own, uint16_t step_index, uint8_t page_state) {
    if (own->page_state == WORK_PAGE_STATE_IDLE || own->step_index != step_index) {
        own->waited_s = 0u;
    }
    own->step_index = step_index;
    own->page_state = page_state;
    own->asked_s = 0u;
    own->paused_ticks = 0u;
    own->tick_fresh = 1u;
}

void page_run_state_on_moved(page_run_state *state, const ev_head *head, const work_page_moved *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) {
        return;
    }
    page_run_enter(state, event->step_index, event->state);
    state->part = event->part;
}

void page_run_state_on_asked(page_run_state *state, const ev_head *head, const work_page_asked *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) {
        return;
    }
    page_run_enter(state, event->step_index, event->state);
    state->part = event->part;
    state->open_num = event->request_num;
    state->last_num = event->request_num;
}

void page_run_state_on_answer(page_run_state *state, const ev_head *head, const pageread_done *event) {
    (void)head;
    if (state->active == 0u || event->request_num != state->open_num) {
        return;
    }
    state->open_num = 0u;
    state->last_outcome = event->outcome;
}

void page_run_state_on_run_ended(page_run_state *state, const ev_head *head, const work_run_ended *event) {
    (void)head;
    if (event->run_id != state->run_id) {
        return;
    }
    state->active = 0u;
    state->open_num = 0u;
    state->page_state = WORK_PAGE_STATE_IDLE;
}

void page_run_state_on_tick(page_run_state *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    state->wake_s = 0u;
    if (state->active == 0u) {
        return;
    }
    uint32_t delta = run_clock_delta(state->tick_fresh, event->missed);
    state->tick_fresh = 0u;
    state->waited_s = run_add_ticks_sat(state->waited_s, delta);
    if (state->open_num != 0u) {
        state->asked_s = run_add_ticks_sat(state->asked_s, delta);
    } else {
        state->paused_ticks = run_add_ticks_sat(state->paused_ticks, delta);
    }
}

void page_run_state_on_wake(page_run_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void page_run_state_on_restart(page_run_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0u;
}
