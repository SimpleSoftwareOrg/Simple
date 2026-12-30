#include "systems/demo_kiosk/system/kiosk_file.h"

#include <stddef.h>

#include "lib/mod/roll/roll.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/kiosk_states.h"

enum { KIOSK_LINKED = 0 };

#include "systems/demo_kiosk/system/kiosk_rows.h"

const ev_system kiosk_file_system = {
    .name = "kiosk",
    .subsystems = kiosk_subsystems,
    .subsystem_count = sizeof kiosk_subsystems / sizeof kiosk_subsystems[0],
    .foreign = &kiosk_foreign,
    .inputs = kiosk_inputs,
    .input_count = sizeof kiosk_inputs / sizeof kiosk_inputs[0],
    .outlets = kiosk_outlets,
    .outlet_count = sizeof kiosk_outlets / sizeof kiosk_outlets[0],
    .step_bytes = 1024,
    .inbox_bytes = 8192,
    .inbox_inputs = 64,
};
