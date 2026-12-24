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
    state->release_tries = 0u;
    state->yes_held = 0u;
    state->acted = 0u;
    state->yes_age_s = 0u;
    memset(&state->spot, 0, sizeof state->spot);
}

void page_run_state_on_run_started(page_run_state *state, const ev_head *head, const work_run_started *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) {
        return;
    }
    memcpy(state->job_id, event->job_id, sizeof state->job_id);
    memcpy(state->pub_id, event->pub_id, sizeof state->pub_id);
    memcpy(state->content_hash, event->content_hash, sizeof state->content_hash);
}

static void page_run_enter(page_run_state *own, uint16_t step_index, uint8_t page_state) {
    bool opened = own->page_state == WORK_PAGE_STATE_START_CLICK && page_state == WORK_PAGE_STATE_LOADING;
    if (own->page_state == WORK_PAGE_STATE_IDLE || own->step_index != step_index || opened) {
        own->waited_s = 0u;
    }
    own->step_index = step_index;
    own->page_state = page_state;
    own->asked_s = 0u;
    own->paused_ticks = 0u;
    own->tick_fresh = 1u;
}

static bool page_run_settles(const page_run_state *state, const work_page_moved *event) {
    return state->ending != 0u && event->run_id == state->run_id && event->state == WORK_PAGE_STATE_IDLE;
}

void page_run_state_on_moved(page_run_state *state, const ev_head *head, const work_page_moved *event) {
    (void)head;
    if (page_run_settles(state, event)) {
        state->ending = 0u;
        state->release_tries = 0u;
        state->open_num = 0u;
        state->page_state = WORK_PAGE_STATE_IDLE;
        return;
    }
    if (state->active == 0u || event->run_id != state->run_id) {
        return;
    }
    page_run_enter(state, event->step_index, event->state);
    state->part = event->part;
    if (event->state == WORK_PAGE_STATE_CLICK) {
        state->acted = 1u;
        state->waited_s = 0u;
    }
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

static bool page_run_keeps_spot(uint8_t page_state) {
    return page_state == WORK_PAGE_STATE_START_FIND || page_state == WORK_PAGE_STATE_START_LOOK || page_state == WORK_PAGE_STATE_FIND ||
           page_state == WORK_PAGE_STATE_SPOT;
}

void page_run_state_on_answer(page_run_state *state, const ev_head *head, const pageread_done *event) {
    (void)head;
    if (state->active == 0u || event->request_num != state->open_num) {
        return;
    }
    if (page_run_keeps_spot(state->page_state)) {
        state->spot = (page_run_spot){.left = event->box_left, .top = event->box_top, .width = event->box_width, .height = event->box_height,
                                      .point_x = event->point_x, .point_y = event->point_y};
    }
    state->open_num = 0u;
    state->last_outcome = event->outcome;
}

static void page_run_order(page_run_state *own, uint8_t page_state, uint64_t request_num) {
    page_run_enter(own, own->step_index, page_state);
    own->open_num = request_num;
    own->last_num = request_num;
}

void page_run_state_on_release_wanted(page_run_state *state, const ev_head *head, const work_page_release_wanted *event) {
    (void)head;
    if (event->run_id != state->run_id) {
        return;
    }
    page_run_order(state, event->state, event->request_num);
    if (event->state != WORK_PAGE_STATE_RELEASES) {
        return;
    }
    state->ending = 1u;
    if (state->release_tries < PAGE_RUN_RELEASE_TRIES) {
        state->release_tries++;
    }
}

void page_run_state_on_link_wanted(page_run_state *state, const ev_head *head, const work_page_link_wanted *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) {
        return;
    }
    page_run_order(state, WORK_PAGE_STATE_LINK, event->request_num);
    state->waited_s = 0u;
}

static void page_run_answered(page_run_state *own, uint32_t run_id, uint64_t request_num) {
    if (own->active != 0u && run_id == own->run_id && request_num == own->open_num) {
        own->open_num = 0u;
    }
}

void page_run_state_on_released(page_run_state *state, const ev_head *head, const work_page_released *event) {
    (void)head;
    page_run_answered(state, event->run_id, event->request_num);
}

void page_run_state_on_link_written(page_run_state *state, const ev_head *head, const work_page_link_written *event) {
    (void)head;
    page_run_answered(state, event->run_id, event->request_num);
}

void page_run_state_on_yes_wanted(page_run_state *state, const ev_head *head, const work_yes_wanted *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) {
        return;
    }
    page_run_order(state, event->before == WORK_YES_BEFORE_OPEN ? WORK_PAGE_STATE_MAY_OPEN : WORK_PAGE_STATE_MAY_CHANGE, event->request_num);
}

void page_run_state_on_yes_answered(page_run_state *state, const ev_head *head, const work_yes_answered *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id || event->request_num != state->open_num) {
        return;
    }
    state->open_num = 0u;
    if (event->yes == 1u) {
        state->yes_held |= (uint8_t)(1u << event->before);
        state->yes_age_s = state->asked_s;
        state->yes_asked_us = event->asked_time_us;
        state->yes_end_us = event->end_time_us;
    }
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
    if (state->active == 0u && state->ending == 0u) {
        return;
    }
    uint32_t delta = run_clock_delta(state->tick_fresh, event->missed);
    state->tick_fresh = 0u;
    state->waited_s = run_add_ticks_sat(state->waited_s, delta);
    state->yes_age_s = run_add_ticks_sat(state->yes_age_s, run_clock_delta(0u, event->missed));
    if (state->open_num != 0u || page_run_is_act(state->page_state)) {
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
