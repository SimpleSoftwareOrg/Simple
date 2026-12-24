#ifndef LIB_SIM_LANDSIM_SRC_LANDSIM_INTERNAL_H
#define LIB_SIM_LANDSIM_SRC_LANDSIM_INTERNAL_H

#include "lib/sim/landsim/landsim.h"

bool landsim_put(landsim *sim);
bool landsim_put_fact(landsim *sim, const landline_fact *fact);
landworld_stack landsim_stack(const landline *line, uint32_t depth);
void landsim_look_at_repairs(landsim *sim, uint32_t depth, uint32_t check, uint32_t build);

void landsim_take_answers(landsim *sim);
typedef enum { LANDSIM_ANY_MACHINE, LANDSIM_OTHER_MACHINE, LANDSIM_LOOK_AT_REPAIRS } landsim_wish;

void landsim_ask_run(landsim *sim, const landworld_stack *stack, uint32_t check, landsim_wish wish);
void landsim_start_build(landsim *sim);

landblame_seen landsim_seen(const landsim *sim, const landworld_stack *stack, uint32_t check);
void landsim_judge(landsim *sim);

#endif
