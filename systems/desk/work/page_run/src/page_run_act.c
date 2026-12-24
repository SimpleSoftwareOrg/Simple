#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"
#include "systems/desk/work/run_plan/run_plan.h"
#include "systems/desk/work/run_rules/run_rules.h"

page_run_who page_run_who_runs(const page_run_state *state) {
    page_run_who who = {.state = state, .plan_hash = state->active_plan_hash, .site_hash = state->active_site_hash,
                        .run_id = state->run_id, .site_id = state->site_id};
    memcpy(who.job_id, state->job_id, sizeof who.job_id);
    memcpy(who.pub_id, state->pub_id, sizeof who.pub_id);
    return who;
}

static void page_run_ask(const page_run_who *who, const page_run_next *next, ev_out *out) {
    work_page_asked asked = {.request_num = who->state->last_num + 1u, .run_id = who->run_id, .question = PAGEREAD_KIND_SCREEN,
                             .screen = who->state->steps[next->step_index].screen, .part = next->part, .state = next->page_state};
    memcpy(asked.plan_hash, who->plan_hash, sizeof asked.plan_hash);
    memcpy(asked.site_hash, who->site_hash, sizeof asked.site_hash);
    asked.step_index = run_u16_of(next->step_index);
    (void)page_run_emit_work_page_asked(out, &asked);
}

static void page_run_pause(const page_run_who *who, const page_run_next *next, ev_out *out) {
    work_page_moved moved = {.run_id = who->run_id, .state = next->page_state, .part = next->part};
    moved.step_index = run_u16_of(next->step_index);
    (void)page_run_emit_work_page_moved(out, &moved);
}

static void page_run_say_stopped(const page_run_who *who, const page_run_next *next, ev_out *out) {
    const page_run_state *state = who->state;
    work_page_stopped stopped = {.run_id = who->run_id, .why = next->why, .outcome = next->outcome, .first_diff = next->first_diff};
    if (state->active != 0u) {
        stopped.step_index = state->step_index;
        stopped.state = state->page_state;
        stopped.part = state->part;
        stopped.request_num = state->open_num;
        stopped.question = state->open_num != 0u ? PAGEREAD_KIND_SCREEN : 0u;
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

void page_run_carry_out(const page_run_who *who, const page_run_next *next, ev_out *out) {
    run_plan_stop spec = {.run_result = WORK_RESULT_DONE};
    if (next->verb == PAGE_RUN_ASK) {
        page_run_ask(who, next, out);
    } else if (next->verb == PAGE_RUN_PAUSE) {
        page_run_pause(who, next, out);
    } else if (next->verb == PAGE_RUN_FINISH) {
        page_run_end(who, spec, out);
    } else if (next->verb == PAGE_RUN_STOP) {
        spec.run_result = WORK_RESULT_STOPPED;
        spec.stop_reason = page_run_stop_reason(next);
        spec.next_action = next->why == WORK_PAGE_WHY_STOP_WANTED ? WORK_NEXT_NONE : WORK_NEXT_PERSON;
        page_run_say_stopped(who, next, out);
        page_run_end(who, spec, out);
    }
}
