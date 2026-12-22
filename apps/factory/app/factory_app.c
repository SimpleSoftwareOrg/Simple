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

static const ev_system *const factory_systems[] = {&factory_system, &factory_front_system};

static const ev_route factory_routes[FACTORY_ROUTES] = {
    {.from = FACTORY_FRONT,
     .from_kind = FACTORY_MCP_CALL_REQUEST_1,
     .into = FACTORY_TASK,
     .into_kind = FACTORY_FOREIGN_CALL_REQUEST_1,
     .entry = &call_request_1_entry},
    {.from = FACTORY_FRONT,
     .from_kind = FACTORY_MCP_ENDPOINTS_VERDICT,
     .into = FACTORY_TASK,
     .into_kind = FACTORY_FOREIGN_ENDPOINTS_VERDICT,
     .entry = &endpoints_verdict_entry},
    {.from = FACTORY_FRONT,
     .from_kind = FACTORY_MCP_CALLER_ASK,
     .into = FACTORY_TASK,
     .into_kind = TASK_CALLER_ASK,
     .entry = &caller_ask_entry},
    {.from = FACTORY_TASK,
     .from_kind = TASK_CALL_REPLY,
     .into = FACTORY_FRONT,
     .into_kind = FACTORY_MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = FACTORY_TASK,
     .from_kind = TASK_DECLARE_ROW,
     .into = FACTORY_FRONT,
     .into_kind = FACTORY_MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = FACTORY_TASK,
     .from_kind = RUN_CALL_REPLY,
     .into = FACTORY_FRONT,
     .into_kind = FACTORY_MCP_CALL_REPLY,
     .entry = &call_reply_entry},
    {.from = FACTORY_TASK,
     .from_kind = RUN_DECLARE_ROW,
     .into = FACTORY_FRONT,
     .into_kind = FACTORY_MCP_DECLARE_ROW,
     .entry = &declare_row_entry},
    {.from = FACTORY_TASK,
     .from_kind = TASK_CALLER_KNOWN,
     .into = FACTORY_FRONT,
     .into_kind = FACTORY_MCP_CALLER_KNOWN,
     .entry = &caller_known_entry},
    {.from = FACTORY_TASK,
     .from_kind = TASK_CALLER_REFUSED,
     .into = FACTORY_FRONT,
     .into_kind = FACTORY_MCP_CALLER_REFUSED,
     .entry = &caller_refused_entry},
};

const ev_application factory_application = {
    .name = "factory",
    .systems = factory_systems,
    .system_count = sizeof factory_systems / sizeof factory_systems[0],
    .routes = factory_routes,
    .route_count = FACTORY_ROUTES,
};

const root_binding factory_bindings[FACTORY_BINDINGS] = {
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_HTTP_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_HTTP_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_IO_LINE, .driver = ROOT_DRIVER_CONSOLE},
    {.system = FACTORY_FRONT,
     .kind = FACTORY_MCP_OUTCALL_REQUEST,
     .reply = FACTORY_MCP_OUTCALL_ANSWERED,
     .driver = ROOT_DRIVER_HTTPS},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = TASK_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_HTTP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = TASK_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = RUN_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = RUN_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = RUN_PROC_START_WANTED, .driver = FACTORY_PROCS_DRIVER},
    {.system = FACTORY_TASK, .kind = RUN_PROC_KILL_WANTED, .driver = FACTORY_PROCS_DRIVER},
    {.system = FACTORY_TASK, .kind = RUN_IO_BLOB_PART, .reply = RUN_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
    {.system = FACTORY_TASK, .kind = RUN_IO_BLOB_CLOSE, .reply = RUN_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
};
