#ifndef SYSTEMS_HOUSE_SYSTEM_TESTS_HOUSE_BENCH_H
#define SYSTEMS_HOUSE_SYSTEM_TESTS_HOUSE_BENCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum {
    HOUSE_BENCH_KINDS = 1024,
    HOUSE_BENCH_REFS = 2048,
    HOUSE_BENCH_INSTANCES = 32,
    HOUSE_BENCH_HOUSE = 0,
    HOUSE_BENCH_FRONT = 1,
    HOUSE_BENCH_VENUE = 2,
    HOUSE_BENCH_SYSTEMS = 3,
    HOUSE_BENCH_ROUTES = 22,
    HOUSE_BENCH_STANDINS = 5
};

typedef struct house_bench_standin {
    ev_module module;
    ev_handler handlers[EV_MAX_HANDLERS];
    ev_emit emits[EV_MAX_EMITS];
    ev_instance instance;
    uint16_t handler_count;
    uint16_t emit_count;
} house_bench_standin;

typedef struct house_bench {
    const ev_system *systems[HOUSE_BENCH_SYSTEMS];
    ev_system front;
    ev_system venue;
    ev_subsystem subsystems[HOUSE_BENCH_STANDINS];
    house_bench_standin standins[HOUSE_BENCH_STANDINS];
    ev_application application;
    evplan plan;
    _Alignas(8) evplan_kind kinds[HOUSE_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[HOUSE_BENCH_REFS];
    _Alignas(8) evplan_instance instances[HOUSE_BENCH_INSTANCES];
} house_bench;

extern const ev_route house_bench_routes[HOUSE_BENCH_ROUTES];

void house_bench_describe(house_bench *bench);
__attribute__((warn_unused_result)) evwire_finding house_bench_check(const house_bench *bench, evwire_mode mode, evwire_report *report);
__attribute__((warn_unused_result)) evplan_rc house_bench_build(house_bench *bench, evwire_mode mode, evwire_report *report);

#endif
