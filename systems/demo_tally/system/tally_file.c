#include "systems/demo_tally/system/tally_file.h"

#include <stddef.h>

#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/system/tally_states.h"

enum { TALLY_LINKED = 0 };

#include "systems/demo_tally/system/tally_rows.h"

const ev_system tally_file_system = {
    .name = "tally",
    .subsystems = tally_subsystems,
    .subsystem_count = sizeof tally_subsystems / sizeof tally_subsystems[0],
    .step_bytes = 1024,
};

const ev_system tally_more_file_system = {
    .name = "more",
    .subsystems = tally_subsystems,
    .subsystem_count = sizeof tally_subsystems / sizeof tally_subsystems[0],
    .step_bytes = 1024,
};
