#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_STATES_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_STATES_H

#include "lib/mod/caller/caller.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/press/press.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/shared/watchbook/watchbook.h"
#include "systems/front/shared/front_people/front_people.h"

typedef struct front_states {
    mcpserve_state serve;
    caller_state caller;
    endpoints_state endpoints;
    declare_state declare;
    signin_state signin;
    fetch_state fetch;
    outcall_state outcall;
    press_state press;
    alerts_state alerts;
    watchbook_state watch;
    front_people_state shared_people;
} front_states;

extern front_states front_memory;

#endif
