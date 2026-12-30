#ifndef SYSTEMS_DEMO_FRONT_SYSTEM_FRONT_STATES_H
#define SYSTEMS_DEMO_FRONT_SYSTEM_FRONT_STATES_H

#include "lib/mod/caller/caller.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"

typedef struct demo_front_states {
    mcpserve_state serve;
    caller_state caller;
    endpoints_state endpoints;
    declare_state declare;
    signin_state signin;
    fetch_state fetch;
    outcall_state outcall;
} demo_front_states;

extern demo_front_states demo_front_memory;

#endif
