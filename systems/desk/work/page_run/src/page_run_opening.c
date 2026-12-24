#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"

bool page_run_is_act(uint8_t page_state) {
    switch (page_state) {
    case WORK_PAGE_STATE_RELEASE_FIRST:
    case WORK_PAGE_STATE_LINK:
    case WORK_PAGE_STATE_START_PAGE:
    case WORK_PAGE_STATE_RELEASES:
    case WORK_PAGE_STATE_START_CLICK:
    case WORK_PAGE_STATE_CLICK:
        return true;
    default:
        return false;
    }
}

uint8_t page_run_question(uint8_t page_state) {
    switch (page_state) {
    case WORK_PAGE_STATE_LOADING:
    case WORK_PAGE_STATE_LOOK:
        return PAGEREAD_KIND_SCREEN;
    case WORK_PAGE_STATE_START_FIND:
    case WORK_PAGE_STATE_START_LOOK:
    case WORK_PAGE_STATE_START_LOOK_AGAIN:
    case WORK_PAGE_STATE_FIND:
    case WORK_PAGE_STATE_SPOT:
    case WORK_PAGE_STATE_SPOT_AGAIN:
        return PAGEREAD_KIND_LOCATE;
    default:
        return 0u;
    }
}

page_run_next page_run_after_release(const page_run_state *state, const work_page_released *event) {
    if (state->page_state != WORK_PAGE_STATE_RELEASE_FIRST || event->request_num != state->open_num || event->run_id != state->run_id) {
        return page_run_stop_for(WORK_PAGE_WHY_ANSWER_NUMBER);
    }
    return page_run_go(PAGE_RUN_WRITE_LINK, WORK_PAGE_STATE_LINK, state);
}

page_run_next page_run_after_link(const page_run_state *state, const work_page_link_written *event) {
    if (state->page_state != WORK_PAGE_STATE_LINK || event->request_num != state->open_num || event->run_id != state->run_id) {
        return page_run_stop_for(WORK_PAGE_WHY_ANSWER_NUMBER);
    }
    if (event->answer != WORK_PAGE_LINK_GOOD) {
        return page_run_stop_with(WORK_PAGE_WHY_LINK, event->answer);
    }
    return page_run_go(PAGE_RUN_PRESS_START, WORK_PAGE_STATE_START_PAGE, state);
}

static page_run_next page_run_after_click(const page_run_state *state) {
    page_run_next look = page_run_go(PAGE_RUN_ASK, WORK_PAGE_STATE_LOADING, state);
    uint32_t after = (uint32_t)state->step_index + 1u;
    if (after < state->step_count && state->steps[after].kind == WORK_PAGE_STEP_OPEN) {
        look.step_index = after;
    }
    return look;
}

page_run_next page_run_after_act(const page_run_state *state) {
    if (state->page_state == WORK_PAGE_STATE_START_PAGE) {
        return page_run_go(PAGE_RUN_PAUSE, WORK_PAGE_STATE_START_PAUSE, state);
    }
    if (state->page_state == WORK_PAGE_STATE_START_CLICK) {
        return page_run_go(PAGE_RUN_ASK, WORK_PAGE_STATE_LOADING, state);
    }
    if (state->page_state == WORK_PAGE_STATE_CLICK) {
        return page_run_after_click(state);
    }
    return page_run_stop_for(WORK_PAGE_WHY_NOT_TAKEN);
}

bool page_run_wants_wake(const page_run_next *next) {
    if (next->verb == PAGE_RUN_STOP) {
        return next->why != WORK_PAGE_WHY_GUEST_GONE;
    }
    return next->verb != PAGE_RUN_NOTHING && next->verb != PAGE_RUN_FINISH && next->verb != PAGE_RUN_SETTLED;
}
