#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { ALL_AT_ONCE = SHIFTS_PER_EVENT };

static contracts_finding found[BENCH_FINDINGS_CAP];

static bool crowd(unsigned event, int hour, int minutes, unsigned shifts) {
    for (unsigned shift = 0; shift < shifts; shift++) {
        bench_shift_spec spec = {event, "2026-11-06", hour, 0, minutes, BENCH_BAR, BENCH_BEN, false};
        if (!bench_shift(&spec)) return false;
    }
    return true;
}

static bool owner_scene(void) {
    staff_contract owner = bench_contract(BENCH_BEN, STAFF_KIND_OWNER, "2026-10-01", 0);
    return bench_scene() && contracts_bench_put(&owner);
}

static size_t unconfirmed(void) {
    size_t count = bench_findings("2026-11-01", "2026-11-29", found);
    return bench_count_rule(found, count, CONTRACTS_RULE_TIMES_NOT_CONFIRMED);
}

static uint32_t planned(void) {
    contracts_world world = contracts_bench_world();
    contracts_print print = {.shifts = 0};
    return contracts_fingerprint(&world, contracts_bench_month("2026-11"), &print) ? print.shifts : 0;
}

static void t_all_the_shifts_of_one_person_at_one_time_are_seen(ctest_t *test) {
    CHECK(test, owner_scene() && crowd(1, 22, 240, ALL_AT_ONCE));
    CHECK_EQ_U64(test, unconfirmed(), ALL_AT_ONCE);
    CHECK_EQ_U64(test, planned(), ALL_AT_ONCE);
}

static void t_short_shifts_inside_four_long_ones_are_seen(ctest_t *test) {
    CHECK(test, owner_scene() && crowd(1, 14, 720, 4) && crowd(2, 16, 60, 1) && crowd(3, 18, 60, 2) && crowd(4, 23, 600, 1));
    CHECK_EQ_U64(test, unconfirmed(), 8);
    CHECK_EQ_U64(test, planned(), 8);
}

static bool shift_at(unsigned event, int hour, int minutes, uint8_t position) {
    bench_shift_spec spec = {event, "2026-11-06", hour, 0, minutes, position, BENCH_BEN, false};
    return bench_shift(&spec);
}

static void t_shifts_that_start_together_are_all_seen(ctest_t *test) {
    CHECK(test, owner_scene() && shift_at(1, 14, 120, BENCH_BAR) && shift_at(2, 15, 60, BENCH_BAR));
    CHECK(test, shift_at(3, 17, 60, BENCH_DOOR) && shift_at(4, 17, 60, BENCH_DOOR) && shift_at(5, 17, 60, BENCH_BAR));
    CHECK_EQ_U64(test, unconfirmed(), 5);
    CHECK_EQ_U64(test, planned(), 5);
}

CTEST_SUITE("contracts_crowd",
            {"all_the_shifts_of_one_person_at_one_time_are_seen", t_all_the_shifts_of_one_person_at_one_time_are_seen},
            {"short_shifts_inside_four_long_ones_are_seen", t_short_shifts_inside_four_long_ones_are_seen},
            {"shifts_that_start_together_are_all_seen", t_shifts_that_start_together_are_all_seen})
