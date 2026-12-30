#ifndef SYSTEMS_SCREENS_SYSTEM_SCREENS_STATES_H
#define SYSTEMS_SCREENS_SYSTEM_SCREENS_STATES_H

#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/screenbook/screenbook.h"
#include "systems/screens/book/screens_people/screens_people.h"

typedef struct screens_states {
    screenbook_state book;
    declare_state declare;
    call_state call;
    screens_people_state shared_people;
} screens_states;

extern screens_states screens_memory;

#endif
