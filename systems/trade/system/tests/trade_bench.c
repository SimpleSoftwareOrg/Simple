#include <stdbool.h>
#include <string.h>

#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/trade/system/tests/trade_bench.h"
#include "systems/trade/system/trade_system.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum { STAND_IN_STEP_BYTES = 1048576 };

typedef struct standin_row {
    uint16_t system;
    const char *module;
    const char *subsystem;
    const ev_catalog *catalog;
} standin_row;

static const standin_row standin_rows[TRADE_BENCH_STANDINS] = {
    {TRADE_BENCH_FRONT, "mcp.source", "mcp", &mcp_catalog},
    {TRADE_BENCH_FRONT, "notify.source", "notify", &notify_catalog},
    {TRADE_BENCH_MONEY, "money.source", "money", &money_catalog},
    {TRADE_BENCH_MONEY, "pos.source", "pos", &pos_catalog},
    {TRADE_BENCH_MONEY, "invoices.source", "invoices", &invoices_catalog},
    {TRADE_BENCH_VENUE, "calendar.source", "calendar", &calendar_catalog},
    {TRADE_BENCH_VENUE, "staff.source", "staff", &staff_catalog},
};

static void handle_nothing(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static trade_bench_standin *standin_of(trade_bench *bench, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < TRADE_BENCH_STANDINS; index++) {
        if (standin_rows[index].system == system && standin_rows[index].catalog->scope == kind / EV_SCOPE_KINDS) {
            return &bench->standins[index];
        }
    }
    return NULL;
}

static bool handles(const trade_bench_standin *standin, uint16_t kind) {
    for (uint16_t index = 0; index < standin->handler_count; index++) {
        if (standin->handlers[index].kind == kind) return true;
    }
    return false;
}

static void place_into(trade_bench *bench, const ev_route *route) {
    trade_bench_standin *standin = standin_of(bench, route->into, route->into_kind);
    if (handles(standin, route->into_kind)) return;
    standin->handlers[standin->handler_count] = (ev_handler){
        .kind = route->into_kind, .least = route->entry->fixed_bytes, .entry = route->entry, .handle = handle_nothing};
    standin->handler_count++;
}

static void place_routes(trade_bench *bench) {
    for (uint16_t index = 0; index < TRADE_BENCH_ROUTES; index++) {
        const ev_route *route = &trade_bench_routes[index];
        trade_bench_standin *standin;
        if (route->from != TRADE_BENCH_TRADE) {
            standin = standin_of(bench, route->from, route->from_kind);
            standin->emits[standin->emit_count] = (ev_emit){.kind = route->from_kind, .most = 1, .entry = route->entry};
            standin->emit_count++;
        }
        if (route->into != TRADE_BENCH_TRADE) place_into(bench, route);
    }
}

static void describe_standin(trade_bench *bench, uint16_t index) {
    trade_bench_standin *standin = &bench->standins[index];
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

void trade_bench_describe(trade_bench *bench) {
    memset(bench, 0, sizeof *bench);
    place_routes(bench);
    for (uint16_t index = 0; index < TRADE_BENCH_STANDINS; index++) describe_standin(bench, index);
    bench->front = standin_system("front", &bench->subsystems[0], 2);
    bench->money = standin_system("money", &bench->subsystems[2], 3);
    bench->venue = standin_system("venue", &bench->subsystems[5], 2);
    bench->systems[TRADE_BENCH_TRADE] = &trade_system;
    bench->systems[TRADE_BENCH_FRONT] = &bench->front;
    bench->systems[TRADE_BENCH_MONEY] = &bench->money;
    bench->systems[TRADE_BENCH_VENUE] = &bench->venue;
    bench->application = (ev_application){.name = "bench", .systems = bench->systems, .system_count = TRADE_BENCH_SYSTEMS,
                                           .routes = trade_bench_routes, .route_count = TRADE_BENCH_ROUTES};
}

evwire_finding trade_bench_check(const trade_bench *bench, evwire_mode mode, evwire_report *report) {
    evwire_args args = {.application = &bench->application, .mode = mode};
    return evwire_check(&args, report);
}

evplan_rc trade_bench_build(trade_bench *bench, evwire_mode mode, evwire_report *report) {
    evplan_args args = {.application = &bench->application, .mode = mode,
                        .tables = {.kinds = bench->kinds, .kind_cap = TRADE_BENCH_KINDS, .refs = bench->refs,
                                   .ref_cap = TRADE_BENCH_REFS, .instances = bench->instances,
                                   .instance_cap = TRADE_BENCH_INSTANCES}};
    return evplan_build(&bench->plan, &args, report);
}
