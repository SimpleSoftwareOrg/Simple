#include <stddef.h>

#include "apps/factory/app/factory_app.h"
#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { PINNED_START_BYTES = 1714680 };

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

CTEST_SUITE("factory_plan",
            {"a_step_fits_the_files_that_exist", t_a_step_fits_the_files_that_exist},
            {"factory_plan_sizes_and_build", t_factory_plan_sizes_and_build},
            {"the_start_step_stays_below_the_budget", t_the_start_step_stays_below_the_budget},
            {"factory_tables_check_passes", t_factory_tables_check_passes})
