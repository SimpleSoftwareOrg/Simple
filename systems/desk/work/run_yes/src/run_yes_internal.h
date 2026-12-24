#ifndef SYSTEMS_DESK_WORK_RUN_YES_SRC_RUN_YES_INTERNAL_H
#define SYSTEMS_DESK_WORK_RUN_YES_SRC_RUN_YES_INTERNAL_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/work/run_yes/run_yes.h"

const run_yes_state *run_yes_read_state(const ev_view *view);
bool run_yes_emit_answered(ev_out *out, const work_yes_answered *event);

void run_yes_on_wanted(const ev_view *view, const ev_head *head, const work_yes_wanted *event, ev_out *out);

void run_yes_state_on_set(run_yes_state *state, const ev_head *head, const work_run_yes_set *event);
void run_yes_state_on_plan(run_yes_state *state, const ev_head *head, const work_page_plan_loaded *event);
void run_yes_state_on_run_started(run_yes_state *state, const ev_head *head, const work_page_run_started *event);
void run_yes_state_on_run_ended(run_yes_state *state, const ev_head *head, const work_run_ended *event);
void run_yes_state_on_answered(run_yes_state *state, const ev_head *head, const work_yes_answered *event);

#endif
