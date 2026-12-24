#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/fleet/work/catalog/work_catalog.h"
#include "systems/fleet/work/catalog/work_lock.h"

static const struct {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} kinds[] = {
    {WORK_REPORT, 4096, &nodework_report_entry},
    {WORK_WANT, 4097, &nodework_want_entry},
    {WORK_REFUSED, 4098, &nodework_refused_entry},
    {WORK_BEAT, 4099, &nodework_beat_entry},
    {WORK_JOB_WANTED, 4100, &nodework_job_wanted_entry},
    {WORK_NODE_CHANGED, 4101, &nodework_node_changed_entry},
    {WORK_LOOK, 4102, &nodework_look_entry},
    {WORK_PLACED, 4103, &nodework_placed_entry},
    {WORK_ENDED, 4104, &nodework_ended_entry},
    {WORK_NOT_STARTED, 4105, &nodework_not_started_entry},
    {WORK_JOB_DROPPED, 4106, &nodework_job_dropped_entry},
};

static void t_work_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&fleet_work_catalog, &report), EVCAT_OK);
}

static void t_work_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&fleet_work_catalog, work_lock, work_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_every_entry_of_the_library_has_its_fixed_number(ctest_t *test) {
    CHECK_EQ_U64(test, fleet_work_catalog.entry_count, sizeof kinds / sizeof kinds[0]);
    CHECK_EQ_U64(test, nodework_library.entry_count, sizeof kinds / sizeof kinds[0]);
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        CHECK_EQ_U64(test, kinds[index].kind, kinds[index].number);
        CHECK(test, evcat_entry(&fleet_work_catalog, kinds[index].kind) == kinds[index].entry);
    }
}

CTEST_SUITE("work_lock",
            {"work_catalog_layout_holds", t_work_catalog_layout_holds},
            {"work_lock_matches_catalog", t_work_lock_matches_catalog},
            {"every_entry_of_the_library_has_its_fixed_number", t_every_entry_of_the_library_has_its_fixed_number})
