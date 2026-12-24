#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"

typedef struct page_run_ring {
    uint8_t find;
    uint8_t look;
    uint8_t pause;
    uint8_t again;
    uint8_t click;
} page_run_ring;

static const page_run_ring page_run_start_ring = {WORK_PAGE_STATE_START_FIND, WORK_PAGE_STATE_START_LOOK, WORK_PAGE_STATE_START_LOOK_PAUSE,
                                                  WORK_PAGE_STATE_START_LOOK_AGAIN, WORK_PAGE_STATE_START_CLICK};
static const page_run_ring page_run_control_ring = {WORK_PAGE_STATE_FIND, WORK_PAGE_STATE_SPOT, WORK_PAGE_STATE_SPOT_PAUSE,
                                                    WORK_PAGE_STATE_SPOT_AGAIN, WORK_PAGE_STATE_CLICK};

static const page_run_ring *page_run_ring_of(uint8_t page_state) {
    return page_state < WORK_PAGE_STATE_LINK ? &page_run_control_ring : &page_run_start_ring;
}

static page_run_spot page_run_spot_of(const pageread_done *done) {
    return (page_run_spot){.left = done->box_left, .top = done->box_top, .width = done->box_width, .height = done->box_height,
                           .point_x = done->point_x, .point_y = done->point_y};
}

static page_run_next page_run_ask_yes(const page_run_state *state, uint8_t page_state, const page_run_spot *spot) {
    page_run_next ask = page_run_go(PAGE_RUN_ASK_YES, page_state, state);
    ask.spot = *spot;
    return ask;
}

static page_run_next page_run_found(const page_run_state *state, const page_run_spot *spot) {
    page_run_next look = page_run_go(PAGE_RUN_ASK, page_run_ring_of(state->page_state)->look, state);
    if (state->page_state == WORK_PAGE_STATE_FIND && (state->yes_held & (1u << WORK_YES_BEFORE_CHANGE)) == 0u) {
        return page_run_ask_yes(state, WORK_PAGE_STATE_MAY_CHANGE, spot);
    }
    look.spot = *spot;
    return look;
}

static page_run_next page_run_after_find(const page_run_state *state, const pageread_done *done) {
    page_run_spot spot = page_run_spot_of(done);
    bool has_point = done->point_x != 0u || done->point_y != 0u;
    if ((done->outcome == PAGEREAD_YES || done->outcome == PAGEREAD_NO) && has_point) {
        return page_run_found(state, &spot);
    }
    bool may_come = done->outcome == PAGEREAD_NONE || done->outcome == PAGEREAD_WRONG_ADDRESS;
    if (state->page_state == WORK_PAGE_STATE_FIND || !may_come) {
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

static page_run_next page_run_after_first_look(const page_run_state *state) {
    if (state->page_state == WORK_PAGE_STATE_START_LOOK && page_run_acts(state)) {
        return page_run_ask_yes(state, WORK_PAGE_STATE_MAY_OPEN, &state->spot);
    }
    return page_run_go(PAGE_RUN_PAUSE, page_run_ring_of(state->page_state)->pause, state);
}

page_run_next page_run_after_spot_answer(const page_run_state *state, const pageread_done *done) {
    const page_run_ring *ring = page_run_ring_of(state->page_state);
    page_run_spot found = page_run_spot_of(done);
    if (state->page_state == ring->find) {
        return page_run_after_find(state, done);
    }
    if (done->outcome != PAGEREAD_YES) {
        return page_run_stop_with(WORK_PAGE_WHY_ANSWER, done->outcome);
    }
    bool first_look = state->page_state == ring->look;
    if (first_look ? !page_run_same_point(&found, &state->spot) : memcmp(&found, &state->spot, sizeof found) != 0) {
        return page_run_stop_with(WORK_PAGE_WHY_MOVED, done->outcome);
    }
    if (first_look) {
        return page_run_after_first_look(state);
    }
    page_run_next click = page_run_go(PAGE_RUN_CLICK, ring->click, state);
    click.spot = found;
    return click;
}

page_run_next page_run_after_spot_pause(const page_run_state *state) {
    page_run_next again = page_run_go(PAGE_RUN_ASK, page_run_ring_of(state->page_state)->again, state);
    again.spot = state->spot;
    return again;
}
