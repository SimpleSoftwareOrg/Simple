#ifndef LIB_SIM_TILLSIM_SRC_TILLSIM_INTERNAL_H
#define LIB_SIM_TILLSIM_SRC_TILLSIM_INTERNAL_H

#include "lib/sim/tillsim/tillsim.h"

enum { TILLSIM_ARRIVES = 1, TILLSIM_ANSWERS_CALL, TILLSIM_PRINTS };

void tillsim_run(tillsim *till, int64_t now_ms);
void tillsim_plan(tillsim *till, const tillsim_event *event);
int64_t tillsim_between(tillsim *till, uint32_t least_ms, uint32_t most_ms);
void tillsim_serve(tillsim *till, const tillsim_event *event, tillsim_answer *answer);
void tillsim_print(tillsim *till, const tillsim_event *event);
tillsim_sale *tillsim_sale_at(tillsim *till, uint32_t number);

#endif
