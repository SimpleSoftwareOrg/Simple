#include "systems/demo_tally/system/tally_served_file.h"

#include <stddef.h>

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"
#include "systems/demo_tally/counts/counts_members/counts_members.h"
#include "systems/demo_tally/counts/counts_view/counts_view.h"
#include "systems/demo_tally/foreign/tally_foreign.h"
#include "systems/demo_tally/system/tally_served_states.h"

enum { TALLY_SERVED_LINKED = 0 };

#include "systems/demo_tally/system/tally_served_rows.h"

const ev_system tally_served_file_system = {
    .name = "tally",
    .subsystems = tally_served_subsystems,
    .subsystem_count = sizeof tally_served_subsystems / sizeof tally_served_subsystems[0],
    .foreign = &tally_foreign,
    .inputs = tally_served_inputs,
    .input_count = sizeof tally_served_inputs / sizeof tally_served_inputs[0],
    .outlets = tally_served_outlets,
    .outlet_count = sizeof tally_served_outlets / sizeof tally_served_outlets[0],
    .step_bytes = 524288,
    .inbox_bytes = 4096,
    .inbox_inputs = 2,
};
