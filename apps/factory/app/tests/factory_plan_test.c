#include <stddef.h>
#include <stdio.h>

#include "apps/factory/app/factory_app.h"
#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"

enum { PINNED_START_BYTES = 1719328, ROOM_FLOOR_BYTES = 200000, LOG_LOOKS = 6 };

static _Alignas(8) evplan_kind plan_kinds[FACTORY_PLAN_KINDS];
static _Alignas(8) evplan_ref plan_refs[FACTORY_PLAN_REFS];
static _Alignas(8) evplan_instance plan_instances[FACTORY_PLAN_INSTANCES];
static evplan plan;
static evwire_report report;

static evplan_rc build_plan(void) {
    evplan_tables tables = {
        .kinds = plan_kinds,
        .kind_cap = FACTORY_PLAN_KINDS,
        .refs = plan_refs,
        .ref_cap = FACTORY_PLAN_REFS,
        .instances = plan_instances,
        .instance_cap = FACTORY_PLAN_INSTANCES,
    };
    evplan_args plan_args = {
        .application = &factory_application,
        .tables = tables,
        .mode = EVWIRE_STRICT,
    };
    report = (evwire_report){0};
    return evplan_build(&plan, &plan_args, &report);
}

static void t_factory_plan_sizes_and_build(ctest_t *test) {
    evplan_counts counts = {0};
    evwire_args wire_args = {.application = &factory_application, .mode = EVWIRE_STRICT};
    report = (evwire_report){0};
    CHECK(test, evplan_need(&factory_application, &counts));
    CHECK(test, counts.kinds <= FACTORY_PLAN_KINDS);
    CHECK(test, counts.refs <= FACTORY_PLAN_REFS);
    CHECK(test, counts.instances <= FACTORY_PLAN_INSTANCES);
    CHECK_EQ_I64(test, evwire_check(&wire_args, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_I64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_the_start_step_stays_below_the_budget(ctest_t *test) {
    CHECK_EQ_I64(test, build_plan(), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(&plan, FACTORY_TASK, EV_KIND_STARTED, false), PINNED_START_BYTES);
    CHECK(test, PINNED_START_BYTES + EV_STEP_REFUSAL_BYTES <= evplan_step_bytes(&plan, FACTORY_TASK));
}

static void t_factory_tables_check_passes(ctest_t *test) {
    char problem[256] = {0};
    CHECK(test, factory_check(NULL, problem, sizeof problem));
}

static void t_a_step_fits_the_files_that_exist(ctest_t *test) {
    for (uint16_t index = 0; index < factory_application.system_count; index++) {
        CHECK(test, factory_application.systems[index]->step_bytes <= FACTORY_FIRST_FILE_GROUP_BYTES);
    }
    CHECK(test, factory_host.group_bytes >= 2u * FACTORY_FIRST_FILE_GROUP_BYTES);
}

static uint64_t larger(uint64_t first, uint64_t second) {
    return first > second ? first : second;
}

static uint64_t bound_of(uint16_t system, uint16_t kind) {
    return larger(evplan_step_bound(&plan, system, kind, false), evplan_step_bound(&plan, system, kind, true));
}

static uint64_t worst_step(uint16_t system, uint16_t *worst_kind) {
    uint64_t worst = 0;
    for (uint32_t kind = 0; kind <= UINT16_MAX; kind++) {
        uint64_t bound = bound_of(system, (uint16_t)kind);
        if (bound <= worst) continue;
        worst = bound;
        *worst_kind = (uint16_t)kind;
    }
    return worst;
}

static void t_the_worst_step_leaves_room_to_grow(ctest_t *test) {
    CHECK_EQ_I64(test, build_plan(), EVPLAN_OK);
    for (uint16_t system = 0; system < factory_application.system_count; system++) {
        uint16_t kind = 0;
        uint64_t used = worst_step(system, &kind) + EV_STEP_REFUSAL_BYTES;
        uint64_t room = used < evplan_step_bytes(&plan, system) ? evplan_step_bytes(&plan, system) - used : 0u;
        printf("factory_plan: system %u has %llu bytes of room in its worst step (kind %u), floor %u\n",
               system, (unsigned long long)room, kind, ROOM_FLOOR_BYTES);
        CHECK(test, room >= ROOM_FLOOR_BYTES);
    }
}

static void t_six_looks_into_the_log_fit_a_step(ctest_t *test) {
    static const uint16_t looks[] = {RUN_CLOCK_TICK, SCREEN_UI_ACTION};
    CHECK_EQ_I64(test, build_plan(), EVPLAN_OK);
    for (uint32_t index = 0; index < sizeof looks / sizeof looks[0]; index++) {
        uint64_t bound = bound_of(FACTORY_TASK, looks[index]);
        uint64_t used = bound + EV_STEP_REFUSAL_BYTES;
        printf("factory_plan: kind %u takes at most %llu of %u bytes of a step\n", looks[index], (unsigned long long)used,
               evplan_step_bytes(&plan, FACTORY_TASK));
        CHECK(test, bound > (uint64_t)LOG_LOOKS * RUN_OUTPUT_TEXT_MAX);
        CHECK(test, used + ROOM_FLOOR_BYTES <= evplan_step_bytes(&plan, FACTORY_TASK));
    }
}

CTEST_SUITE("factory_plan",
            {"six_looks_into_the_log_fit_a_step", t_six_looks_into_the_log_fit_a_step},
            {"the_worst_step_leaves_room_to_grow", t_the_worst_step_leaves_room_to_grow},
            {"a_step_fits_the_files_that_exist", t_a_step_fits_the_files_that_exist},
            {"factory_plan_sizes_and_build", t_factory_plan_sizes_and_build},
            {"the_start_step_stays_below_the_budget", t_the_start_step_stays_below_the_budget},
            {"factory_tables_check_passes", t_factory_tables_check_passes})
