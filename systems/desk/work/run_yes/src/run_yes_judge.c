#include <string.h>

#include "systems/desk/work/run_yes/src/run_yes_internal.h"
#include "systems/desk/work/site_rest/site_rest.h"

static bool run_yes_same(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, WORK_HASH_BYTES) == 0;
}

static uint8_t run_yes_plan_problem(const run_yes_state *state, const run_yes_start *start) {
    if (state->has_plan == 0u || !run_yes_same(state->plan_hash, start->plan_hash) || !run_yes_same(state->site_hash, start->site_hash)) {
        return WORK_YES_WHY_OTHER_PLAN;
    }
    return state->own_test == 1u ? WORK_YES_WHY_NONE : WORK_YES_WHY_SWITCHED_OFF;
}

static uint8_t run_yes_host_problem(const run_yes_state *state, const run_yes_start *start) {
    uint8_t key[WORK_HASH_BYTES];
    if (state->taken_back != 0u) return WORK_YES_WHY_TAKEN_BACK;
    if (state->given == 0u) return WORK_YES_WHY_NOT_GIVEN;
    if (start->time_us < state->given_time_us || start->time_us >= state->end_time_us) return WORK_YES_WHY_OVER;
    if (!run_yes_same(state->yes_plan_hash, start->plan_hash) || !run_yes_same(state->yes_site_hash, start->site_hash)) {
        return WORK_YES_WHY_OTHER_PLAYBOOK;
    }
    if (!run_yes_same(state->yes_text_hash, start->text_hash)) return WORK_YES_WHY_OTHER_TEXT;
    site_rest_site_key(start->site_id, key);
    return run_yes_same(state->yes_site_key, key) ? WORK_YES_WHY_NONE : WORK_YES_WHY_OTHER_SITE;
}

static uint8_t run_yes_problem(const run_yes_state *state, const run_yes_start *start) {
    uint8_t why = run_yes_plan_problem(state, start);
    return why != WORK_YES_WHY_NONE ? why : run_yes_host_problem(state, start);
}

uint8_t run_yes_start_problem(const run_yes_state *state, const run_yes_start *start) {
    uint8_t why = run_yes_problem(state, start);
    if (why != WORK_YES_WHY_NONE) return why;
    return state->used == 0u && state->run_open == 0u ? WORK_YES_WHY_NONE : WORK_YES_WHY_USED;
}

static uint8_t run_yes_question_problem(const run_yes_state *state, const ev_head *head, const work_yes_wanted *event) {
    const run_yes_start start = {.plan_hash = event->plan_hash, .site_hash = event->site_hash, .text_hash = event->text_hash,
                                 .time_us = head->time_us, .site_id = event->site_id};
    uint8_t why = run_yes_problem(state, &start);
    if (why != WORK_YES_WHY_NONE) return why;
    return state->used != 0u && state->used_run_id == event->run_id ? WORK_YES_WHY_NONE : WORK_YES_WHY_USED;
}

void run_yes_on_wanted(const ev_view *view, const ev_head *head, const work_yes_wanted *event, ev_out *out) {
    const run_yes_state *state = run_yes_read_state(view);
    if (state == NULL || event->request_num <= state->last_num || state->run_open == 0u || event->run_id != state->run_id) {
        return;
    }
    work_yes_answered answer = {.request_num = event->request_num, .asked_time_us = head->time_us, .run_id = event->run_id,
                                .before = event->before, .why = run_yes_question_problem(state, head, event)};
    if (answer.why == WORK_YES_WHY_NONE) {
        answer.yes = 1u;
        answer.end_time_us = state->end_time_us;
    }
    answer.sender = answer.why == WORK_YES_WHY_OTHER_PLAN || answer.why == WORK_YES_WHY_SWITCHED_OFF ? 0u : WORK_SENT_BY_HOST;
    (void)run_yes_emit_answered(out, &answer);
}
