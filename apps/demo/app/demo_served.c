#include "apps/demo/app/demo_app.h"

#include "systems/demo_front/system/front_system.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/system/tally_system.h"

static const ev_system *const demo_served_systems[] = {&kiosk_system, &tally_served_system, &demo_front_system};

const ev_application demo_served_application = {
    .name = "demo",
    .systems = demo_served_systems,
    .system_count = sizeof demo_served_systems / sizeof demo_served_systems[0],
    .routes = demo_served_routes,
    .route_count = DEMO_SERVED_ROUTES,
};
