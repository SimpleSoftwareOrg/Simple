#include <string.h>

#include "systems/desk/work/page_run/src/page_run_internal.h"
#include "systems/desk/work/run_plan/run_plan.h"
#include "systems/desk/work/run_rules/run_rules.h"

static void page_run_reject(ev_out *out, uint16_t reason, uint16_t detail) {
    work_rejected event;
    run_plan_reject_event(0u, reason, detail, &event);
    (void)page_run_emit_work_rejected(out, &event);
}

static bool page_run_same_plan(const page_run_state *state, const work_page_plan_loaded *plan) {
    return memcmp(state->active_plan_hash, plan->plan_hash, WORK_HASH_BYTES) == 0 &&
           memcmp(state->active_site_hash, plan->site_hash, WORK_HASH_BYTES) == 0;
}

void page_run_on_plan(const ev_view *view, const ev_head *head, const work_page_plan_loaded *event, ev_out *out) {
    const page_run_state *state = page_run_read_state(view);
    if (state == NULL) {
        return;
    }
    if (!run_page_header_ok(event, head->len - WORK_PAGE_PLAN_LOADED_BYTES)) {
        page_run_reject(out, WORK_REJECT_BAD_PLAYBOOK, 0u);
        return;
    }
    if (state->active != 0u && !page_run_same_plan(state, event)) {
        page_run_halt(view, WORK_PAGE_WHY_DESCRIPTION, out);
    }
}

static uint16_t page_run_ready_problem(const ev_view *view, const page_run_state *state, const work_site_start_allowed *event) {
    const run_state *other = page_run_read_run(view);
    const site_rest_state *rest = page_run_read_rest(view);
    if (other == NULL || rest == NULL || state->active != 0u || state->ending != 0u || other->active != 0u) {
        return WORK_REJECT_BUSY;
    }
    if (site_rest_open_count(rest) > 0u) {
        return WORK_REJECT_BUSY;
    }
    if ((event->flags & ~WORK_RUN_FLAG_MASK) != 0u) {
        return WORK_REJECT_BAD_FLAGS;
    }
    return page_run_plan_runnable(state) ? 0u : WORK_REJECT_BAD_STEP;
}

static bool page_run_start_refused(const ev_view *view, const ev_head *head, const work_site_start_allowed *event, ev_out *out) {
    const page_run_state *state = page_run_read_state(view);
    uint16_t problem = page_run_ready_problem(view, state, event);
    uint16_t detail = event->flags;
    if (problem == 0u && page_run_acts(state)) {
        detail = page_run_yes_problem(view, state, head, event);
        problem = detail == WORK_YES_WHY_NONE ? 0u : WORK_REJECT_NO_YES;
    } else if (problem == 0u && !page_run_released(state, page_run_read_rest(view), event->site_id)) {
        problem = WORK_REJECT_NOT_RELEASED;
    }
    if (problem != 0u) {
        page_run_reject(out, problem, detail);
    }
    return problem != 0u;
}

static uint32_t page_run_new_id(const page_run_state *state, const run_state *other) {
    uint32_t last = state->run_id > other->run_id ? state->run_id : other->run_id;
    if (other->last_run_id > last) {
        last = other->last_run_id;
    }
    return last == UINT32_MAX ? 1u : last + 1u;
}

static void page_run_say_started(const page_run_who *who, const work_site_start_allowed *event, ev_out *out) {
    work_page_run_started page = {.run_id = who->run_id, .site_id = who->site_id, .step_count = who->state->step_count};
    work_run_started started = {.run_id = who->run_id, .site_id = who->site_id, .step_count = who->state->step_count, .flags = event->flags};
    memcpy(page.plan_hash, who->plan_hash, sizeof page.plan_hash);
    memcpy(page.site_hash, who->site_hash, sizeof page.site_hash);
    memcpy(started.job_id, event->job_id, sizeof started.job_id);
    memcpy(started.pub_id, event->pub_id, sizeof started.pub_id);
    memcpy(started.playbook_hash, who->plan_hash, sizeof started.playbook_hash);
    memcpy(started.content_hash, event->content_hash, sizeof started.content_hash);
    (void)page_run_emit_work_page_run_started(out, &page);
    (void)page_run_emit_work_run_started(out, &started);
}

static page_run_next page_run_opening(const run_state *other) {
    if (other->console_locked != 0u) {
        return page_run_stop_for(WORK_PAGE_WHY_PERSON);
    }
    return other->monitor_down != 0u ? page_run_stop_for(WORK_PAGE_WHY_MONITOR_DOWN) : page_run_first();
}

static void page_run_begin(const ev_view *view, const page_run_state *state, const work_site_start_allowed *event, ev_out *out) {
    const run_state *other = page_run_read_run(view);
    page_run_who who = {.state = state, .plan_hash = state->plan_hash, .site_hash = state->site_hash, .site_id = event->site_id};
    clockwake_need need = {.seconds = 1u, .data_time = false};
    who.run_id = page_run_new_id(state, other);
    memcpy(who.job_id, event->job_id, sizeof who.job_id);
    memcpy(who.pub_id, event->pub_id, sizeof who.pub_id);
    page_run_next next = page_run_opening(other);
    page_run_say_started(&who, event, out);
    page_run_carry_out(&who, &next, out);
    if (page_run_wants_wake(&next)) {
        (void)clockwake_after_step(out, PAGE_RUN_SLOT_CLOCK_WAKE, need, state->wake_s);
    }
}

void page_run_on_start_allowed(const ev_view *view, const ev_head *head, const work_site_start_allowed *event, ev_out *out) {
    const page_run_state *state = page_run_read_state(view);
    if (state == NULL || state->has_plan == 0u || memcmp(event->playbook_hash, state->plan_hash, WORK_HASH_BYTES) != 0) {
        return;
    }
    if (!page_run_start_refused(view, head, event, out)) {
        page_run_begin(view, state, event, out);
    }
}
