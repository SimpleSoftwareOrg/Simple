#include "apps/demo/file/demo_parts.h"

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/demo_served_sizes.h"
#include "systems/demo_front/system/front_file.h"
#include "systems/demo_kiosk/system/kiosk_file.h"
#include "systems/demo_tally/system/tally_served_file.h"

static const ev_system *const file_systems[] = {&kiosk_file_system, &tally_served_file_system, &demo_front_next_system};

const ev_application demo_parts_application = {
    .name = "demo",
    .systems = file_systems,
    .system_count = sizeof file_systems / sizeof file_systems[0],
    .routes = demo_served_routes,
    .route_count = DEMO_SERVED_ROUTES,
};

static const ev_system *const first_systems[] = {&kiosk_file_system, &tally_served_file_system, &demo_front_file_system};

const ev_application demo_parts_first_application = {
    .name = "demo",
    .systems = first_systems,
    .system_count = sizeof first_systems / sizeof first_systems[0],
    .routes = demo_served_routes,
    .route_count = DEMO_SERVED_ROUTES,
};
