#ifndef APPS_DEMO_APP_TESTS_SERVED_KIT_H
#define APPS_DEMO_APP_TESTS_SERVED_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/app/demo_app.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

typedef struct served_bench {
    evplan plan;
    evwire_report report;
    _Alignas(8) evplan_kind kinds[DEMO_SERVED_PLAN_KINDS];
    _Alignas(8) evplan_ref refs[DEMO_SERVED_PLAN_REFS];
    _Alignas(8) evplan_instance instances[DEMO_SERVED_PLAN_INSTANCES];
} served_bench;

typedef struct served_rows {
    uint16_t system;
    const declare_state *state;
} served_rows;

__attribute__((warn_unused_result)) evplan_rc served_bench_build(served_bench *bench, evwire_mode mode);
__attribute__((warn_unused_result)) const ev_entry *served_entry_of(const ev_system *system, uint16_t kind);
__attribute__((warn_unused_result)) bool served_outlet_of(const ev_system *system, uint16_t kind);
__attribute__((warn_unused_result)) bool served_input_of(const ev_system *system, uint16_t kind);
__attribute__((warn_unused_result)) bool served_binding_fits(const root_binding *binding);
__attribute__((warn_unused_result)) uint16_t served_rows_find(served_rows *found, uint16_t capacity);

#endif
