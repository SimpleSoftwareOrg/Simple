#include "apps/factory/app/factory_app.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/factory_front/mcp/catalog/mcp_catalog.h"
#include "systems/factory_front/system/front_system.h"
#include "systems/factory_work/foreign/factory_foreign.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/system/factory_system.h"
#include "systems/factory_work/task/catalog/task_catalog.h"

static const ev_system *const factory_systems[] = {
#include "apps/factory/app/factory_work_systems.h"
#include "apps/factory/app/factory_front_systems.h"
};

static const ev_route factory_routes[] = {
#include "apps/factory/app/factory_front_routes.h"
#include "apps/factory/app/factory_work_routes.h"
};

_Static_assert(sizeof factory_systems / sizeof factory_systems[0] == FACTORY_SYSTEMS, "every system has its place");

const ev_application factory_application = {
    .name = "factory",
    .systems = factory_systems,
    .system_count = FACTORY_SYSTEMS,
    .routes = factory_routes,
    .route_count = sizeof factory_routes / sizeof factory_routes[0],
};
