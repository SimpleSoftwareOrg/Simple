#ifndef SYSTEMS_DEMO_TALLY_SYSTEM_TALLY_STATES_H
#define SYSTEMS_DEMO_TALLY_SYSTEM_TALLY_STATES_H

#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/counter/counter.h"

typedef struct tally_states {
    counter_state counter;
    roll_state roll;
} tally_states;

extern tally_states tally_memory;

#endif
