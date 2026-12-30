#ifndef SYSTEMS_DEMO_KIOSK_SYSTEM_KIOSK_STATES_H
#define SYSTEMS_DEMO_KIOSK_SYSTEM_KIOSK_STATES_H

#include "lib/mod/roll/roll.h"
#include "systems/demo_kiosk/desk/desk/desk.h"

typedef struct kiosk_states {
    desk_state desk;
    roll_state roll;
} kiosk_states;

extern kiosk_states kiosk_memory;

#endif
