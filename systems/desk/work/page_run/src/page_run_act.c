#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"
#include "systems/desk/work/run_plan/run_plan.h"
#include "systems/desk/work/run_rules/run_rules.h"

page_run_who page_run_who_runs(const page_run_state *state, int64_t time_us) {
    page_run_who who = {.state = state, .plan_hash = state->active_plan_hash, .site_hash = state->active_site_hash,
                        .time_us = time_us, .run_id = state->run_id, .site_id = state->site_id};
    memcpy(who.job_id, state->job_id, sizeof who.job_id);
    memcpy(who.pub_id, state->pub_id, sizeof who.pub_id);
    return who;
}

static void page_run_ask(const page_run_who *who, const page_run_next *next, ev_out *out) {
    work_page_asked asked = {.request_num = who->state->last_num + 1u, .run_id = who->run_id, .question = page_run_question(next->page_state),
                             .screen = who->state->steps[next->step_index].screen, .part = next->part, .state = next->page_state};
    memcpy(asked.plan_hash, who->plan_hash, sizeof asked.plan_hash);
    memcpy(asked.site_hash, who->site_hash, sizeof asked.site_hash);
    asked.step_index = run_u16_of(next->step_index);
    if (asked.question == PAGEREAD_KIND_LOCATE && next->page_state >= WORK_PAGE_STATE_LINK) {
        asked.flags = WORK_PAGE_ASKED_START_PAGE;
    }
    if (next->spot.point_x != 0u || next->spot.point_y != 0u) {
        asked.flags |= WORK_PAGE_ASKED_AT;
        asked.at_x = next->spot.point_x;
        asked.at_y = next->spot.point_y;
    }
    (void)page_run_emit_work_page_asked(out, &asked);
}

static void page_run_pause(const page_run_who *who, const page_run_next *next, ev_out *out) {
    work_page_moved moved = {.run_id = who->run_id, .state = next->page_state, .part = next->part};
    moved.step_index = run_u16_of(next->step_index);
    (void)page_run_emit_work_page_moved(out, &moved);
}

static void page_run_let_go(const page_run_who *who, uint8_t page_state, ev_out *out) {
    work_page_release_wanted wanted = {.request_num = who->state->last_num + 1u, .run_id = who->run_id, .state = page_state};
    if (who->state->ending != 0u) {
        wanted.request_num = who->state->open_num;
    }
    (void)page_run_emit_work_page_release_wanted(out, &wanted);
}

static void page_run_write_link(const page_run_who *who, ev_out *out) {
    work_page_link_wanted wanted = {.request_num = who->state->last_num + 1u, .run_id = who->run_id};
    memcpy(wanted.plan_hash, who->plan_hash, sizeof wanted.plan_hash);
    memcpy(wanted.site_hash, who->site_hash, sizeof wanted.site_hash);
    (void)page_run_emit_work_page_link_wanted(out, &wanted);
}

static void page_run_ask_yes_now(const page_run_who *who, const page_run_next *next, ev_out *out) {
    work_yes_wanted wanted = {.request_num = who->state->last_num + 1u, .run_id = who->run_id, .site_id = who->site_id,
                              .before = page_run_before(next->page_state)};
    memcpy(wanted.plan_hash, who->plan_hash, sizeof wanted.plan_hash);
    memcpy(wanted.site_hash, who->site_hash, sizeof wanted.site_hash);
    memcpy(wanted.text_hash, who->state->content_hash, sizeof wanted.text_hash);
    (void)page_run_emit_work_yes_wanted(out, &wanted);
}

static void page_run_press_start(const page_run_who *who, const page_run_next *next, ev_out *out) {
    work_guest_key_wanted wanted = {.key_code = GUEST_KEY_HOME, .site_id = who->site_id, .modifiers = GUEST_MOD_ALT};
    page_run_pause(who, next, out);
    (void)page_run_emit_guest_key_wanted(out, &wanted);
}

static void page_run_click(const page_run_who *who, const page_run_next *next, ev_out *out) {
    work_guest_click_wanted wanted = {.pos_x = next->spot.point_x, .pos_y = next->spot.point_y, .site_id = who->site_id, .button = PAGE_RUN_BUTTON_LEFT};
    page_run_pause(who, next, out);
    (void)page_run_emit_guest_click_wanted(out, &wanted);
}

static void page_run_say_stopped(const page_run_who *who, const page_run_next *next, ev_out *out) {
    const page_run_state *state = who->state;
    work_page_stopped stopped = {.run_id = who->run_id, .why = next->why, .outcome = next->outcome, .first_diff = next->first_diff};
    if (state->active != 0u) {
        stopped.step_index = state->step_index;
        stopped.state = state->page_state;
        stopped.part = state->part;
        stopped.request_num = state->open_num;
        stopped.question = state->open_num != 0u ? page_run_question(state->page_state) : 0u;
        stopped.screen = state->steps[state->step_index].screen;
    }
    (void)page_run_emit_work_page_stopped(out, &stopped);
}

static void page_run_end(const page_run_who *who, run_plan_stop spec, ev_out *out) {
    run_plan_stop_ctx ctx = {.run_id = who->run_id, .site_id = who->site_id};
    work_run_ended ended;
    memcpy(ctx.job_id, who->job_id, sizeof ctx.job_id);
    memcpy(ctx.pub_id, who->pub_id, sizeof ctx.pub_id);
    uint16_t last_step = who->state->active != 0u ? who->state->step_index : 0u;
    run_plan_run_ended_for_stop(&ctx, last_step, spec, &ended);
    (void)page_run_emit_work_run_ended(out, &ended);
}

static void page_run_stop(const page_run_who *who, const page_run_next *next, ev_out *out) {
    run_plan_stop spec = {.run_result = WORK_RESULT_STOPPED, .stop_reason = page_run_stop_reason(next), .next_action = WORK_NEXT_PERSON};
    if (next->why == WORK_PAGE_WHY_STOP_WANTED) {
        spec.next_action = WORK_NEXT_NONE;
    }
    page_run_say_stopped(who, next, out);
    page_run_end(who, spec, out);
    if (next->why != WORK_PAGE_WHY_GUEST_GONE) {
        page_run_let_go(who, WORK_PAGE_STATE_RELEASES, out);
    }
}

static void page_run_click_or_stop(const page_run_who *who, const page_run_next *next, ev_out *out) {
    page_run_next stop = page_run_stop_with(WORK_PAGE_WHY_JOB, WORK_YES_WHY_OVER);
    if (page_run_may_click(who, next->page_state)) {
        page_run_click(who, next, out);
    } else {
        page_run_stop(who, &stop, out);
    }
}

static void page_run_act(const page_run_who *who, const page_run_next *next, ev_out *out) {
    if (next->verb == PAGE_RUN_LET_GO) {
        page_run_let_go(who, next->page_state, out);
    } else if (next->verb == PAGE_RUN_WRITE_LINK) {
        page_run_write_link(who, out);
    } else if (next->verb == PAGE_RUN_PRESS_START) {
        page_run_press_start(who, next, out);
    } else if (next->verb == PAGE_RUN_CLICK) {
        page_run_click_or_stop(who, next, out);
    } else if (next->verb == PAGE_RUN_ASK_YES) {
        page_run_ask_yes_now(who, next, out);
    }
}

void page_run_carry_out(const page_run_who *who, const page_run_next *next, ev_out *out) {
    run_plan_stop done = {.run_result = WORK_RESULT_DONE};
    if (next->verb == PAGE_RUN_ASK) {
        page_run_ask(who, next, out);
    } else if (next->verb == PAGE_RUN_PAUSE || next->verb == PAGE_RUN_SETTLED) {
        page_run_pause(who, next, out);
    } else if (next->verb == PAGE_RUN_FINISH) {
        page_run_end(who, done, out);
    } else if (next->verb == PAGE_RUN_STOP) {
        page_run_stop(who, next, out);
    } else {
        page_run_act(who, next, out);
    }
}
