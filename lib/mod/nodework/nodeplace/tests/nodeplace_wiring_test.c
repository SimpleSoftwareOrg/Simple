#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/nodeplace/tests/nodeplace_bench.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { KINDS = 64, REFS = 64, INSTANCES = 4, STEP_BYTES = 65536, INBOX_BYTES = 65536, INBOX_INPUTS = 64,
       LARGEST_STEP = 39080 };

static const ev_kind_ref outlets[] = {
    {FARM_WANT, &nodework_want_entry},
    {FARM_JOB_DROPPED, &nodework_job_dropped_entry},
};

static evplan plan;

static evplan_rc build(uint32_t step_bytes, evwire_report *report) {
    static evplan_kind kinds[KINDS];
    static evplan_ref refs[REFS];
    static evplan_instance instances[INSTANCES];
    static ev_system system;
    static const ev_system *const systems[] = {&system};
    static const ev_application application = {.name = "demo", .systems = systems, .system_count = 1};
    evplan_args args = {.application = &application, .mode = EVWIRE_STRICT,
                        .tables = {.kinds = kinds, .kind_cap = KINDS, .refs = refs, .ref_cap = REFS,
                                   .instances = instances, .instance_cap = INSTANCES}};
    system = (ev_system){.name = "demo", .subsystems = farm_subsystem(), .subsystem_count = 1, .inputs = farm_inputs(),
                         .input_count = FARM_INPUTS, .outlets = outlets,
                         .outlet_count = sizeof outlets / sizeof outlets[0], .step_bytes = step_bytes,
                         .inbox_bytes = INBOX_BYTES, .inbox_inputs = INBOX_INPUTS};
    return evplan_build(&plan, &args, report);
}

static uint64_t largest_bound(void) {
    uint64_t largest = evplan_step_bound(&plan, 0, EV_KIND_STARTED, false);
    for (uint32_t index = 0; index < FARM_INPUTS; index++) {
        uint64_t bound = evplan_step_bound(&plan, 0, farm_inputs()[index].kind, false);
        if (bound > largest) largest = bound;
    }
    return largest;
}

static void t_book_and_placement_fit_a_step_of_64_kib(ctest_t *test) {
    evwire_report report;
    CHECK(test, farm_open());
    CHECK_EQ_I64(test, build(STEP_BYTES, &report), EVPLAN_OK);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "ok");
    (void)printf("largest step: %" PRIu64 " bytes\n", largest_bound());
    CHECK_EQ_U64(test, largest_bound(), LARGEST_STEP);
    CHECK_EQ_U64(test, evplan_step_bound(&plan, 0, FARM_REPORT, false), LARGEST_STEP);
    CHECK_EQ_I64(test, build(LARGEST_STEP + EV_STEP_REFUSAL_BYTES, &report), EVPLAN_OK);
    CHECK_EQ_I64(test, build(LARGEST_STEP + EV_STEP_REFUSAL_BYTES - 1, &report), EVPLAN_WIRING);
}

CTEST_SUITE("nodeplace_wiring", {"book_and_placement_fit_a_step_of_64_kib", t_book_and_placement_fit_a_step_of_64_kib})
