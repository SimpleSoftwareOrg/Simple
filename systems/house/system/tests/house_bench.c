#include <stdbool.h>
#include <string.h>

#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/house/system/house_system.h"
#include "systems/house/system/tests/house_bench.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum { STAND_IN_STEP_BYTES = 1048576 };

typedef struct standin_row {
    uint16_t system;
    const char *module;
    const char *subsystem;
    const ev_catalog *catalog;
} standin_row;

static const standin_row standin_rows[HOUSE_BENCH_STANDINS] = {
    {HOUSE_BENCH_FRONT, "mcp.source", "mcp", &mcp_catalog},
    {HOUSE_BENCH_FRONT, "notify.source", "notify", &notify_catalog},
    {HOUSE_BENCH_VENUE, "calendar.source", "calendar", &calendar_catalog},
    {HOUSE_BENCH_VENUE, "people.source", "people", &people_catalog},
    {HOUSE_BENCH_VENUE, "staff.source", "staff", &staff_catalog},
};

static void handle_nothing(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static house_bench_standin *standin_of(house_bench *bench, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < HOUSE_BENCH_STANDINS; index++) {
        if (standin_rows[index].system == system && standin_rows[index].catalog->scope == kind / EV_SCOPE_KINDS) {
            return &bench->standins[index];
        }
    }
    return NULL;
}

static bool handles(const house_bench_standin *standin, uint16_t kind) {
    for (uint16_t index = 0; index < standin->handler_count; index++) {
        if (standin->handlers[index].kind == kind) return true;
    }
    return false;
}

static void place_handler(house_bench *bench, const ev_route *route) {
    house_bench_standin *standin = standin_of(bench, route->into, route->into_kind);
    if (handles(standin, route->into_kind)) return;
    standin->handlers[standin->handler_count] = (ev_handler){
        .kind = route->into_kind, .least = route->entry->fixed_bytes, .entry = route->entry, .handle = handle_nothing};
    standin->handler_count++;
}

static void place_routes(house_bench *bench) {
    for (uint16_t index = 0; index < HOUSE_BENCH_ROUTES; index++) {
        const ev_route *route = &house_bench_routes[index];
        house_bench_standin *standin;
        if (route->from != HOUSE_BENCH_HOUSE) {
            standin = standin_of(bench, route->from, route->from_kind);
            standin->emits[standin->emit_count] = (ev_emit){.kind = route->from_kind, .most = 1, .entry = route->entry};
            standin->emit_count++;
        }
        if (route->into != HOUSE_BENCH_HOUSE) place_handler(bench, route);
    }
}

static void describe_standin(house_bench *bench, uint16_t index) {
    house_bench_standin *standin = &bench->standins[index];
    standin->handlers[standin->handler_count] = (ev_handler){
        .kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = handle_nothing,
        .emits = standin->emits, .emit_count = standin->emit_count};
    standin->handler_count++;
    standin->module = (ev_module){.name = standin_rows[index].module, .handlers = standin->handlers,
                                  .handler_count = standin->handler_count};
    standin->instance = (ev_instance){.module = &standin->module};
    bench->subsystems[index] = (ev_subsystem){.name = standin_rows[index].subsystem, .catalog = standin_rows[index].catalog,
                                              .instances = &standin->instance, .instance_count = 1};
}

static ev_system standin_system(const char *name, const ev_subsystem *subsystems, uint16_t count) {
    return (ev_system){.name = name, .subsystems = subsystems, .subsystem_count = count, .step_bytes = STAND_IN_STEP_BYTES};
}

void house_bench_describe(house_bench *bench) {
    memset(bench, 0, sizeof *bench);
    place_routes(bench);
    for (uint16_t index = 0; index < HOUSE_BENCH_STANDINS; index++) describe_standin(bench, index);
    bench->front = standin_system("front", &bench->subsystems[0], 2);
    bench->venue = standin_system("venue", &bench->subsystems[2], 3);
    bench->systems[HOUSE_BENCH_HOUSE] = &house_system;
    bench->systems[HOUSE_BENCH_FRONT] = &bench->front;
    bench->systems[HOUSE_BENCH_VENUE] = &bench->venue;
    bench->application = (ev_application){.name = "bench", .systems = bench->systems, .system_count = HOUSE_BENCH_SYSTEMS,
                                           .routes = house_bench_routes, .route_count = HOUSE_BENCH_ROUTES};
}

evwire_finding house_bench_check(const house_bench *bench, evwire_mode mode, evwire_report *report) {
    evwire_args args = {.application = &bench->application, .mode = mode};
    return evwire_check(&args, report);
}

evplan_rc house_bench_build(house_bench *bench, evwire_mode mode, evwire_report *report) {
    evplan_args args = {.application = &bench->application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = HOUSE_BENCH_KINDS, .refs = bench->refs,
                                   .ref_cap = HOUSE_BENCH_REFS, .instances = bench->instances,
                                   .instance_cap = HOUSE_BENCH_INSTANCES}};
    return evplan_build(&bench->plan, &args, report);
}
