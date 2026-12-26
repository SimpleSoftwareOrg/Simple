#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/fleet/app/fleet_app.h"
#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/fleet/system/fleet_system.h"
#include "systems/fleet/work/catalog/work_catalog.h"

enum { LARGEST_STEP = 39080 };

static evplan plan;

static evplan_rc build(evwire_report *report) {
    evplan_args args = {.application = &fleet_application, .mode = EVWIRE_STRICT, .tables = fleet_host.tables};
    return evplan_build(&plan, &args, report);
}

static uint64_t largest_bound(void) {
    uint64_t largest = evplan_step_bound(&plan, FLEET_HEAD, EV_KIND_STARTED, false);
    for (uint16_t index = 0; index < fleet_system.input_count; index++) {
        uint64_t bound = evplan_step_bound(&plan, FLEET_HEAD, fleet_system.inputs[index].kind, false);
        if (bound > largest) largest = bound;
    }
    return largest;
}

static uint32_t scratch_of(const ev_subsystem *part) {
    uint32_t largest = 0;
    for (uint16_t index = 0; index < part->instance_count; index++) {
        const uint32_t bytes = part->instances[index].module->scratch_bytes;
        if (bytes > largest) largest = bytes;
    }
    return largest;
}

static uint32_t largest_scratch(void) {
    uint32_t largest = 0;
    for (uint16_t index = 0; index < fleet_system.subsystem_count; index++) {
        const uint32_t bytes = scratch_of(&fleet_system.subsystems[index]);
        if (bytes > largest) largest = bytes;
    }
    return largest;
}

static void t_the_application_builds_in_strict_mode(ctest_t *test) {
    evwire_report report;
    CHECK_EQ_I64(test, build(&report), EVPLAN_OK);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "ok");
    CHECK_EQ_U64(test, fleet_application.system_count, 1);
    CHECK_EQ_U64(test, fleet_system.outlet_count, 1);
    CHECK_EQ_U64(test, fleet_system.outlets[0].kind, WORK_WANT);
    (void)printf("largest step: %" PRIu64 " bytes\n", largest_bound());
    CHECK_EQ_U64(test, largest_bound(), LARGEST_STEP);
    CHECK_EQ_U64(test, evplan_step_bound(&plan, FLEET_HEAD, WORK_REPORT, false), LARGEST_STEP);
}

static void t_tables_and_memory_have_the_size_the_host_needs(ctest_t *test) {
    evplan_counts counts = {0};
    CHECK(test, evplan_need(&fleet_application, &counts));
    CHECK_EQ_U64(test, counts.kinds, FLEET_PLAN_KINDS);
    CHECK_EQ_U64(test, counts.refs, FLEET_PLAN_REFS);
    CHECK_EQ_U64(test, counts.instances, FLEET_PLAN_INSTANCES);
    CHECK_EQ_U64(test, evhost_memory_bytes(&fleet_host), fleet_host.memory.size);
    CHECK_EQ_U64(test, evhost_drain_bytes(&fleet_host), fleet_host.reserve_bytes);
}

static void t_the_host_has_scratch_for_every_module(ctest_t *test) {
    CHECK(test, largest_scratch() > 0);
    CHECK(test, fleet_host.scratch_bytes >= largest_scratch());
}

CTEST_SUITE("fleet_wiring",
            {"the_application_builds_in_strict_mode", t_the_application_builds_in_strict_mode},
            {"tables_and_memory_have_the_size_the_host_needs", t_tables_and_memory_have_the_size_the_host_needs},
            {"the_host_has_scratch_for_every_module", t_the_host_has_scratch_for_every_module})
