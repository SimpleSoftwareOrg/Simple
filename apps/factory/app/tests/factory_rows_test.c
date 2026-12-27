#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/factory_front/system/factory_front_table.h"
#include "systems/factory_work/foreign/factory_foreign.h"
#include "systems/factory_work/run/run_tools/run_tools.h"
#include "systems/factory_work/task/task_ask/task_ask.h"

static const char *const systems_before[] = {"factory", "factory_front"};
static const declare_table *const tables_before[] = {&task_ask_table, &run_tools_table, &factory_front_table};

static const ev_route routes_before[] = {
    {FACTORY_FRONT, FACTORY_MCP_CALL_REQUEST_1, FACTORY_TASK, FACTORY_FOREIGN_CALL_REQUEST_1, &call_request_1_entry, false},
    {FACTORY_FRONT, FACTORY_MCP_ENDPOINTS_VERDICT, FACTORY_TASK, FACTORY_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry, false},
    {FACTORY_FRONT, FACTORY_MCP_CALLER_ASK, FACTORY_TASK, TASK_CALLER_ASK, &caller_ask_entry, false},
    {FACTORY_TASK, TASK_CALL_REPLY, FACTORY_FRONT, FACTORY_MCP_CALL_REPLY, &call_reply_entry, false},
    {FACTORY_TASK, TASK_DECLARE_ROW, FACTORY_FRONT, FACTORY_MCP_DECLARE_ROW, &declare_row_entry, false},
    {FACTORY_TASK, RUN_CALL_REPLY, FACTORY_FRONT, FACTORY_MCP_CALL_REPLY, &call_reply_entry, false},
    {FACTORY_TASK, RUN_DECLARE_ROW, FACTORY_FRONT, FACTORY_MCP_DECLARE_ROW, &declare_row_entry, false},
    {FACTORY_TASK, TASK_CALLER_KNOWN, FACTORY_FRONT, FACTORY_MCP_CALLER_KNOWN, &caller_known_entry, false},
    {FACTORY_TASK, TASK_CALLER_REFUSED, FACTORY_FRONT, FACTORY_MCP_CALLER_REFUSED, &caller_refused_entry, false},
};

static const root_binding bindings_before[] = {
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_HTTP_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_HTTP_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_IO_LINE, .driver = ROOT_DRIVER_CONSOLE},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_OUTCALL_REQUEST, .reply = FACTORY_MCP_OUTCALL_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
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

static bool same_route(const ev_route *first, const ev_route *second) {
    return first->from == second->from && first->from_kind == second->from_kind && first->into == second->into &&
           first->into_kind == second->into_kind && first->entry == second->entry && first->backfill == second->backfill;
}

static bool same_binding(const root_binding *first, const root_binding *second) {
    return first->system == second->system && first->kind == second->kind && first->reply == second->reply &&
           first->driver == second->driver;
}

static size_t routes_kept(void) {
    const size_t wanted = sizeof routes_before / sizeof routes_before[0];
    size_t kept = 0;
    for (uint16_t row = 0; row < factory_application.route_count && kept < wanted; row++) {
        if (same_route(&factory_application.routes[row], &routes_before[kept])) kept++;
    }
    return kept;
}

static size_t bindings_kept(void) {
    const size_t wanted = sizeof bindings_before / sizeof bindings_before[0];
    size_t kept = 0;
    for (size_t row = 0; row < FACTORY_BINDINGS && kept < wanted; row++) {
        if (same_binding(&factory_bindings[row], &bindings_before[kept])) kept++;
    }
    return kept;
}

static size_t tables_kept(void) {
    const size_t wanted = sizeof tables_before / sizeof tables_before[0];
    size_t kept = 0;
    for (uint16_t row = 0; row < factory_tables.count && kept < wanted; row++) {
        if (factory_tables.tables[row] == tables_before[kept]) kept++;
    }
    return kept;
}

static void t_the_plan_is_the_same_as_before(ctest_t *test) {
    CHECK_EQ_U64(test, routes_kept(), sizeof routes_before / sizeof routes_before[0]);
    CHECK_EQ_U64(test, bindings_kept(), sizeof bindings_before / sizeof bindings_before[0]);
    CHECK_EQ_U64(test, tables_kept(), sizeof tables_before / sizeof tables_before[0]);
}

static void t_a_system_never_leaves_its_place(ctest_t *test) {
    const size_t wanted = sizeof systems_before / sizeof systems_before[0];
    CHECK(test, factory_application.system_count >= wanted);
    for (size_t place = 0; place < wanted; place++) {
        CHECK_EQ_STR(test, factory_application.systems[place]->name, systems_before[place]);
    }
}

CTEST_SUITE("factory_rows", {"the_plan_is_the_same_as_before", t_the_plan_is_the_same_as_before},
            {"a_system_never_leaves_its_place", t_a_system_never_leaves_its_place})
