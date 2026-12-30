#include "systems/demo_front/system/front_file.h"

#include <stddef.h>

#include "lib/mod/caller/caller.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/http/http.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_front/system/demo_front_table.h"
#include "systems/demo_front/system/front_states.h"
#include "systems/demo_front/system/front_system.h"

enum { FRONT_LINKED = 0, FRONT_NEXT = 1 };

#include "systems/demo_front/system/front_rows.h"

const ev_system demo_front_next_system = {
    .name = "demo_front",
    .subsystems = front_subsystems,
    .subsystem_count = sizeof front_subsystems / sizeof front_subsystems[0],
    .inputs = front_inputs,
    .input_count = sizeof front_inputs / sizeof front_inputs[0],
    .outlets = front_outlets,
    .outlet_count = sizeof front_outlets / sizeof front_outlets[0],
    .step_bytes = FRONT_STEP_BYTES,
    .inbox_bytes = FRONT_INBOX_BYTES,
    .inbox_inputs = FRONT_INBOX_INPUTS,
};
