#ifndef SYSTEMS_TRADE_SYSTEM_TESTS_TRADE_BENCH_H
#define SYSTEMS_TRADE_SYSTEM_TESTS_TRADE_BENCH_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum {
    TRADE_BENCH_KINDS = 1024,
    TRADE_BENCH_REFS = 2048,
    TRADE_BENCH_INSTANCES = 32,
    TRADE_BENCH_TRADE = 0,
    TRADE_BENCH_FRONT = 1,
    TRADE_BENCH_MONEY = 2,
    TRADE_BENCH_VENUE = 3,
    TRADE_BENCH_SYSTEMS = 4,
    TRADE_BENCH_ROUTES = 28,
    TRADE_BENCH_STANDINS = 7
};

typedef struct trade_bench_standin {
    ev_module module;
    ev_handler handlers[EV_MAX_HANDLERS];
    ev_emit emits[EV_MAX_EMITS];
    ev_instance instance;
    uint16_t handler_count;
    uint16_t emit_count;
} trade_bench_standin;

typedef struct trade_bench {
    const ev_system *systems[TRADE_BENCH_SYSTEMS];
    ev_system front;
    ev_system money;
    ev_system venue;
    ev_subsystem subsystems[TRADE_BENCH_STANDINS];
    trade_bench_standin standins[TRADE_BENCH_STANDINS];
    ev_application application;
    evplan plan;
    _Alignas(8) evplan_kind kinds[TRADE_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[TRADE_BENCH_REFS];
    _Alignas(8) evplan_instance instances[TRADE_BENCH_INSTANCES];
} trade_bench;

extern const ev_route trade_bench_routes[TRADE_BENCH_ROUTES];

void trade_bench_describe(trade_bench *bench);
__attribute__((warn_unused_result)) evwire_finding trade_bench_check(const trade_bench *bench, evwire_mode mode, evwire_report *report);
__attribute__((warn_unused_result)) evplan_rc trade_bench_build(trade_bench *bench, evwire_mode mode, evwire_report *report);

#endif
