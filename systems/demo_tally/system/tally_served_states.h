#ifndef SYSTEMS_DEMO_TALLY_SYSTEM_TALLY_SERVED_STATES_H
#define SYSTEMS_DEMO_TALLY_SYSTEM_TALLY_SERVED_STATES_H

#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/counts/counts_members/counts_members.h"

typedef struct tally_served_states {
    counter_state counter;
    roll_state roll;
    call_state call;
    declare_state declare;
    counts_members_state members;
} tally_served_states;

extern tally_served_states tally_served_memory;

#endif
