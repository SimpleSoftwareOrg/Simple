#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"

enum { PAGE_RUN_USEC = 1000000 };

bool page_run_acts(const page_run_state *state) {
    for (uint32_t idx = 0; idx < state->step_count; idx++) {
        if (state->steps[idx].kind != WORK_PAGE_STEP_OPEN) {
            return true;
        }
    }
    return false;
}

uint8_t page_run_before(uint8_t page_state) {
    if (page_state == WORK_PAGE_STATE_MAY_OPEN) {
        return WORK_YES_BEFORE_OPEN;
    }
    return page_state == WORK_PAGE_STATE_MAY_CHANGE ? WORK_YES_BEFORE_CHANGE : 0u;
}

uint8_t page_run_yes_problem(const ev_view *view, const page_run_state *state, const ev_head *head, const work_site_start_allowed *event) {
    const run_yes_state *yes = page_run_read_yes(view);
    const run_yes_start start = {.plan_hash = state->plan_hash, .site_hash = state->site_hash, .text_hash = event->content_hash,
                                 .time_us = head->time_us, .site_id = event->site_id};
    return yes == NULL ? WORK_YES_WHY_NO_ANSWER : run_yes_start_problem(yes, &start);
}

page_run_next page_run_after_yes_answer(const page_run_state *state, const work_yes_answered *event) {
    uint8_t before = page_run_before(state->page_state);
    if (before == 0u || event->request_num != state->open_num || event->before != before) {
        return page_run_stop_for(WORK_PAGE_WHY_ANSWER_NUMBER);
    }
    if (event->yes != 1u) {
        return page_run_stop_with(WORK_PAGE_WHY_JOB, event->why);
    }
    if (before == WORK_YES_BEFORE_OPEN) {
        return page_run_go(PAGE_RUN_PAUSE, WORK_PAGE_STATE_START_LOOK_PAUSE, state);
    }
    page_run_next look = page_run_go(PAGE_RUN_ASK, WORK_PAGE_STATE_SPOT, state);
    look.spot = state->spot;
    return look;
}

static bool page_run_yes_fresh(const page_run_state *state, int64_t time_us) {
    return state->yes_age_s < PAGE_RUN_YES_GOOD_S && time_us - state->yes_asked_us < (int64_t)PAGE_RUN_YES_GOOD_S * PAGE_RUN_USEC;
}

static bool page_run_yes_holds(const page_run_state *state, uint8_t before, int64_t time_us) {
    return (state->yes_held & (1u << before)) != 0u && time_us >= state->yes_asked_us && time_us < state->yes_end_us;
}

bool page_run_may_click(const page_run_who *who, uint8_t page_state) {
    const page_run_state *state = who->state;
    if (page_state == WORK_PAGE_STATE_START_CLICK) {
        return !page_run_acts(state) ||
               (page_run_yes_holds(state, WORK_YES_BEFORE_OPEN, who->time_us) && page_run_yes_fresh(state, who->time_us));
    }
    return page_run_yes_holds(state, WORK_YES_BEFORE_CHANGE, who->time_us) &&
           (state->acted != 0u || page_run_yes_fresh(state, who->time_us));
}
