#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"

bool page_run_is_act(uint8_t page_state) {
    switch (page_state) {
    case WORK_PAGE_STATE_RELEASE_FIRST:
    case WORK_PAGE_STATE_LINK:
    case WORK_PAGE_STATE_START_PAGE:
    case WORK_PAGE_STATE_RELEASES:
    case WORK_PAGE_STATE_START_CLICK:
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

page_run_next page_run_after_act(const page_run_state *state) {
    if (state->page_state == WORK_PAGE_STATE_START_PAGE) {
        return page_run_go(PAGE_RUN_PAUSE, WORK_PAGE_STATE_START_PAUSE, state);
    }
    if (state->page_state == WORK_PAGE_STATE_START_CLICK) {
        return page_run_go(PAGE_RUN_ASK, WORK_PAGE_STATE_LOADING, state);
    }
    return page_run_stop_for(WORK_PAGE_WHY_NOT_TAKEN);
}

static page_run_spot page_run_spot_of(const pageread_done *done) {
    return (page_run_spot){.left = done->box_left, .top = done->box_top, .width = done->box_width, .height = done->box_height,
                           .point_x = done->point_x, .point_y = done->point_y};
}

static page_run_next page_run_start_found(const page_run_state *state, const pageread_done *done) {
    bool has_point = done->point_x != 0u || done->point_y != 0u;
    if ((done->outcome == PAGEREAD_YES || done->outcome == PAGEREAD_NO) && has_point) {
        page_run_next look = page_run_go(PAGE_RUN_ASK, WORK_PAGE_STATE_START_LOOK, state);
        look.spot = page_run_spot_of(done);
        return look;
    }
    if (done->outcome != PAGEREAD_NONE && done->outcome != PAGEREAD_WRONG_ADDRESS) {
        return page_run_stop_with(WORK_PAGE_WHY_ANSWER, done->outcome);
    }
    if (page_run_time_over(state)) {
        return page_run_stop_with(WORK_PAGE_WHY_NOT_THERE, done->outcome);
    }
    return page_run_go(PAGE_RUN_PAUSE, WORK_PAGE_STATE_START_PAUSE, state);
}

static bool page_run_same_point(const page_run_spot *left, const page_run_spot *right) {
    return left->point_x == right->point_x && left->point_y == right->point_y;
}

page_run_next page_run_after_start_answer(const page_run_state *state, const pageread_done *done) {
    page_run_spot found = page_run_spot_of(done);
    if (state->page_state == WORK_PAGE_STATE_START_FIND) {
        return page_run_start_found(state, done);
    }
    if (done->outcome != PAGEREAD_YES) {
        return page_run_stop_with(WORK_PAGE_WHY_ANSWER, done->outcome);
    }
    bool first_look = state->page_state == WORK_PAGE_STATE_START_LOOK;
    if (first_look ? !page_run_same_point(&found, &state->spot) : memcmp(&found, &state->spot, sizeof found) != 0) {
        return page_run_stop_with(WORK_PAGE_WHY_MOVED, done->outcome);
    }
    if (first_look) {
        return page_run_go(PAGE_RUN_PAUSE, WORK_PAGE_STATE_START_LOOK_PAUSE, state);
    }
    page_run_next click = page_run_go(PAGE_RUN_CLICK, WORK_PAGE_STATE_START_CLICK, state);
    click.spot = found;
    return click;
}

bool page_run_wants_wake(const page_run_next *next) {
    if (next->verb == PAGE_RUN_STOP) {
        return next->why != WORK_PAGE_WHY_GUEST_GONE;
    }
    return next->verb != PAGE_RUN_NOTHING && next->verb != PAGE_RUN_FINISH && next->verb != PAGE_RUN_SETTLED;
}
