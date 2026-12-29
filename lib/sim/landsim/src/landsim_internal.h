#ifndef LIB_SIM_LANDSIM_SRC_LANDSIM_INTERNAL_H
#define LIB_SIM_LANDSIM_SRC_LANDSIM_INTERNAL_H

#include "lib/sim/landsim/landsim.h"

void landsim_note(landsim *sim);
void landsim_note_fact(landsim *sim, const landline_fact *fact);
__attribute__((warn_unused_result)) bool landsim_put(landsim *sim);
__attribute__((warn_unused_result)) bool landsim_put_fact(landsim *sim, const landline_fact *fact);
void landsim_follow_main(landsim *sim);
void landsim_finish_landing(landsim *sim);
void landsim_keep_lost(landsim *sim);
void landsim_start_again(landsim *sim);
__attribute__((warn_unused_result)) landworld_stack landsim_stack(const landline *line, uint32_t depth);
void landsim_look_at_repairs(landsim *sim, uint32_t depth, uint32_t check, uint32_t build);

typedef enum { LANDSIM_ANSWERED, LANDSIM_FAILED, LANDSIM_SILENT, LANDSIM_STOPPED } landsim_end;

void landsim_note_run(landsim_state *state, const landbook_run *run);
void landsim_note_end(landsim_machine *machine, landsim_end end, uint32_t time_s);
void landsim_note_try(landsim_state *state, const landline_fact *fact);
__attribute__((warn_unused_result)) uint32_t landsim_tried(const landsim_state *state, uint64_t digest);
__attribute__((warn_unused_result)) bool landsim_may_work(const landsim *sim, uint32_t machine);
__attribute__((warn_unused_result)) uint32_t landsim_red_machines(const landsim_state *state, const landbook_key *key);
__attribute__((warn_unused_result)) uint32_t landsim_witnesses(const landsim *sim, const landbook_key *key);

__attribute__((warn_unused_result)) landsim_job *landsim_new_job(landsim *sim);
void landsim_open_job(landsim *sim, landsim_job *job, landworld_rc rc);
void landsim_take_answers(landsim *sim);

__attribute__((warn_unused_result)) bool landsim_is_run_open(const landsim_state *state, uint32_t machine);
void landsim_end_late_jobs(landsim *sim);
typedef enum { LANDSIM_ANY_MACHINE, LANDSIM_OTHER_MACHINE, LANDSIM_LOOK_AT_REPAIRS } landsim_wish;

void landsim_ask_run(landsim *sim, const landworld_stack *stack, uint32_t check, landsim_wish wish);
void landsim_start_build(landsim *sim);

__attribute__((warn_unused_result)) landblame_seen landsim_seen(const landsim *sim, const landworld_stack *stack, uint32_t check);
void landsim_judge(landsim *sim);

#endif
