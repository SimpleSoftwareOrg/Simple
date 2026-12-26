#include "apps/fleet/app/fleet_app.h"

#include "systems/fleet/system/fleet_system.h"

static const ev_system *const fleet_systems[] = {&fleet_system};

const ev_application fleet_application = {
    .name = "fleet",
    .systems = fleet_systems,
    .system_count = sizeof fleet_systems / sizeof fleet_systems[0],
};
