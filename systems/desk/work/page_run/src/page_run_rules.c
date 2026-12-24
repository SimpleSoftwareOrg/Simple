#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"

bool page_run_plan_runnable(const page_run_state *state) {
    for (uint32_t idx = 0; idx < state->step_count; idx++) {
        if (state->steps[idx].kind != WORK_PAGE_STEP_OPEN && state->steps[idx].kind != WORK_PAGE_STEP_CLICK) {
            return false;
        }
    }
    uint8_t wanted_job = page_run_acts(state) ? WORK_PAGE_JOB_PREPARE : WORK_PAGE_JOB_CHECK_SIGNED_IN;
    return state->job == wanted_job && state->step_count > 0u && state->steps[0].kind == WORK_PAGE_STEP_OPEN;
}

bool page_run_released(const page_run_state *state, const site_rest_state *rest, uint16_t site_id) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_key(site_id, site_key);
    return state->own_test != 0u && site_rest_site_looking(rest, site_key, state->site_hash);
}

static bool page_run_last_part(const page_run_state *state) {
    uint8_t screen = state->steps[state->step_index].screen;
    uint32_t seen = ((uint32_t)state->part + 1u) * WORK_PAGE_PART_CONTROLS;
    return seen >= state->screen_controls[screen];
}

page_run_next page_run_go(page_run_verb verb, uint8_t page_state, const page_run_state *state) {
    return (page_run_next){.verb = verb, .page_state = page_state, .step_index = state->step_index};
}

page_run_next page_run_first(void) {
    return (page_run_next){.verb = PAGE_RUN_LET_GO, .page_state = WORK_PAGE_STATE_RELEASE_FIRST};
}

page_run_next page_run_stop_for(uint8_t why) {
    return page_run_stop_with(why, 0u);
}

page_run_next page_run_stop_with(uint8_t why, uint8_t outcome) {
    return (page_run_next){.verb = PAGE_RUN_STOP, .why = why, .outcome = outcome};
}

bool page_run_time_over(const page_run_state *state) {
    return (uint64_t)state->waited_s * 1000u >= state->steps[state->step_index].wait_ms;
}

page_run_next page_run_next_step(const page_run_state *state) {
    page_run_next next = page_run_go(PAGE_RUN_ASK, WORK_PAGE_STATE_LOADING, state);
    next.step_index++;
    if (next.step_index >= state->step_count) {
        next.verb = PAGE_RUN_FINISH;
    } else if (state->steps[next.step_index].kind == WORK_PAGE_STEP_CLICK) {
        next.page_state = WORK_PAGE_STATE_FIND;
    }
    return next;
}

static page_run_next page_run_after_shown(const page_run_state *state) {
    page_run_next next = page_run_go(PAGE_RUN_ASK, state->page_state, state);
    if (!page_run_last_part(state)) {
        next.part = state->part;
        next.part++;
        return next;
    }
    if (state->page_state == WORK_PAGE_STATE_LOADING) {
        return page_run_go(PAGE_RUN_PAUSE, WORK_PAGE_STATE_LOOK_PAUSE, state);
    }
    return page_run_next_step(state);
}

static bool page_run_may_still_load(uint8_t outcome) {
    return outcome == PAGEREAD_NONE || outcome == PAGEREAD_WRONG_ADDRESS || outcome == PAGEREAD_UNMARKED;
}

page_run_next page_run_after_answer(const page_run_state *state, const pageread_done *done) {
    if (done->request_num != state->open_num || page_run_question(state->page_state) == 0u) {
        return page_run_stop_for(WORK_PAGE_WHY_ANSWER_NUMBER);
    }
    if (page_run_question(state->page_state) == PAGEREAD_KIND_LOCATE) {
        return page_run_after_spot_answer(state, done);
    }
    if (done->outcome == PAGEREAD_YES) {
        return page_run_after_shown(state);
    }
    page_run_next stop = {.verb = PAGE_RUN_STOP, .why = WORK_PAGE_WHY_ANSWER, .outcome = done->outcome, .first_diff = done->first_diff};
    if (state->page_state != WORK_PAGE_STATE_LOADING || !page_run_may_still_load(done->outcome)) {
        return stop;
    }
    if (page_run_time_over(state)) {
        stop.why = WORK_PAGE_WHY_NOT_THERE;
        return stop;
    }
    return page_run_go(PAGE_RUN_PAUSE, WORK_PAGE_STATE_LOAD_PAUSE, state);
}

static page_run_next page_run_after_silence(const page_run_state *state) {
    if (page_run_question(state->page_state) != 0u) {
        return page_run_stop_for(WORK_PAGE_WHY_NO_ANSWER);
    }
    if (page_run_before(state->page_state) != 0u) {
        return page_run_stop_with(WORK_PAGE_WHY_JOB, WORK_YES_WHY_NO_ANSWER);
    }
    return page_run_stop_for(state->page_state == WORK_PAGE_STATE_LINK ? WORK_PAGE_WHY_LINK : WORK_PAGE_WHY_NOT_TAKEN);
}

static page_run_next page_run_ending_tick(const page_run_state *state, uint32_t delta) {
    if (state->release_tries >= PAGE_RUN_RELEASE_TRIES) {
        return (page_run_next){.verb = PAGE_RUN_NOTHING};
    }
    bool late = delta >= PAGE_RUN_ACT_LIMIT_S || state->asked_s + delta >= PAGE_RUN_ACT_LIMIT_S;
    return late ? page_run_go(PAGE_RUN_LET_GO, WORK_PAGE_STATE_RELEASES, state) : (page_run_next){.verb = PAGE_RUN_WAIT};
}

static page_run_next page_run_after_pause(const page_run_state *state) {
    if (state->page_state == WORK_PAGE_STATE_START_LOOK_PAUSE || state->page_state == WORK_PAGE_STATE_SPOT_PAUSE) {
        return page_run_after_spot_pause(state);
    }
    bool on_start_page = state->page_state == WORK_PAGE_STATE_START_PAUSE;
    return page_run_go(PAGE_RUN_ASK, on_start_page ? WORK_PAGE_STATE_START_FIND : WORK_PAGE_STATE_LOOK, state);
}

static uint32_t page_run_limit(uint8_t page_state) {
    if (page_run_is_act(page_state)) {
        return PAGE_RUN_ACT_LIMIT_S;
    }
    return page_run_before(page_state) != 0u ? PAGE_RUN_YES_LIMIT_S : PAGE_RUN_ANSWER_LIMIT_S;
}

page_run_next page_run_after_tick(const page_run_state *state, uint32_t delta) {
    if (state->ending != 0u) {
        return page_run_ending_tick(state, delta);
    }
    if (state->open_num != 0u || page_run_is_act(state->page_state)) {
        uint32_t limit = page_run_limit(state->page_state);
        bool silent = delta >= limit || state->asked_s + delta >= limit;
        return silent ? page_run_after_silence(state) : (page_run_next){.verb = PAGE_RUN_WAIT};
    }
    if (state->page_state == WORK_PAGE_STATE_LOAD_PAUSE) {
        return page_run_go(PAGE_RUN_ASK, WORK_PAGE_STATE_LOADING, state);
    }
    if (delta >= PAGE_RUN_LOOK_PAUSE_TICKS || state->paused_ticks + delta >= PAGE_RUN_LOOK_PAUSE_TICKS) {
        return page_run_after_pause(state);
    }
    return (page_run_next){.verb = PAGE_RUN_WAIT};
}

static uint8_t page_run_answer_reason(uint8_t outcome) {
    if (outcome == PAGEREAD_NONE || outcome == PAGEREAD_SEVERAL) {
        return WORK_STOP_CONTROL_MISSING;
    }
    if (outcome == PAGEREAD_SILENT || outcome == PAGEREAD_BAD_REQUEST || outcome == PAGEREAD_UNUSABLE) {
        return WORK_STOP_VERIFIER_UNAVAILABLE;
    }
    return WORK_STOP_UNEXPECTED_SCREEN;
}

static uint8_t page_run_refusal_reason(uint8_t refused) {
    return refused >= GUEST_REFUSE_CAP_ACTIONS && refused <= GUEST_REFUSE_CAP_SITES ? WORK_STOP_CAP_REACHED : WORK_STOP_UNEXPECTED_SCREEN;
}

static uint8_t page_run_act_reason(const page_run_next *next) {
    switch (next->why) {
    case WORK_PAGE_WHY_ANSWER:
        return page_run_answer_reason(next->outcome);
    case WORK_PAGE_WHY_NOT_TAKEN:
        return page_run_refusal_reason(next->outcome);
    case WORK_PAGE_WHY_MOVED:
        return WORK_STOP_UNEXPECTED_SCREEN;
    case WORK_PAGE_WHY_LINK:
        return WORK_STOP_VERIFIER_UNAVAILABLE;
    default:
        return WORK_STOP_NONE;
    }
}

uint8_t page_run_stop_reason(const page_run_next *next) {
    switch (next->why) {
    case WORK_PAGE_WHY_ANSWER_NUMBER:
    case WORK_PAGE_WHY_NO_ANSWER:
        return WORK_STOP_VERIFIER_UNAVAILABLE;
    case WORK_PAGE_WHY_NOT_THERE:
        return WORK_STOP_CAP_REACHED;
    case WORK_PAGE_WHY_PERSON:
        return WORK_STOP_PERSON_AT_CONSOLE;
    case WORK_PAGE_WHY_MONITOR_DOWN:
        return WORK_STOP_MONITOR_DOWN;
    case WORK_PAGE_WHY_GUEST_GONE:
        return WORK_STOP_VM_GONE;
    default:
        return page_run_act_reason(next);
    }
}
