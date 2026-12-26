#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/nodeplace/tests/nodeplace_bench.h"

enum { NODE = 2, OTHER_NODE = 5, SECOND_US = 1000000 };

static void want_jobs(ctest_t *test, uint32_t count, uint32_t amount) {
    nodework_demand demand = farm_demand(amount);
    for (uint32_t index = 0; index < count; index++) CHECK(test, farm_want_job(&demand, NODEWORK_EXCLUSIVE) != 0);
}

static bool join(uint16_t node, uint32_t amount) {
    nodework_demand size = farm_demand(amount);
    return farm_join(node, &size);
}

static void t_one_job_on_an_idle_fleet_is_placed_in_its_own_step(ctest_t *test) {
    nodework_demand demand = farm_demand(4);
    farm_placed placed = {0};
    uint64_t job;
    CHECK(test, farm_open());
    CHECK(test, join(NODE, 4));
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    job = farm_want_job(&demand, NODEWORK_PURE);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_U64(test, placed.event.job, job);
    CHECK_EQ_U64(test, placed.event.node, NODE);
    CHECK_EQ_U64(test, placed.event.cluster, FARM_CLUSTER);
    CHECK_EQ_U64(test, placed.event.epoch, NODEBOOK_EPOCH);
    CHECK_EQ_U64(test, farm_open_tries(job), 1);
}

static void t_a_report_with_32_ends_places_no_job_twice(ctest_t *test) {
    farm_end end = {.node = NODE, .phase = NODEWORK_ENDED, .cause = NODEWORK_CAUSE_REBOOT};
    farm_placed placed = {0};
    uint64_t last = 0;
    CHECK(test, farm_open());
    CHECK(test, join(NODE, 100));
    want_jobs(test, NODEWORK_TRIES_MOST, 1);
    CHECK(test, join(OTHER_NODE, 100));
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_I64(test, farm_report_all(&end), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), NODEPLACE_MOST);
    for (uint32_t which = 0; farm_placed_at(which, &placed); which++) {
        CHECK(test, placed.event.job > last);
        CHECK_EQ_U64(test, placed.event.node, OTHER_NODE);
        CHECK_EQ_U64(test, farm_open_tries(placed.event.job), 1);
        last = placed.event.job;
    }
}

static void t_a_step_places_the_first_32_of_40_jobs(ctest_t *test) {
    farm_placed placed = {0};
    uint64_t last = 0;
    nodework_demand size = farm_demand(100);
    CHECK(test, farm_open());
    want_jobs(test, 40, 1);
    farm_set_size(NODE, &size);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_HEALTHY), EVTEST_OK);
    CHECK_EQ_I64(test, farm_health(OTHER_NODE, NODEWORK_HEALTHY), EVTEST_OK);
    farm_set_size(OTHER_NODE, &size);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_I64(test, farm_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 32);
    for (uint32_t which = 0; farm_placed_at(which, &placed); which++) {
        CHECK(test, placed.event.job > last);
        last = placed.event.job;
    }
    CHECK_EQ_I64(test, farm_report(OTHER_NODE), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 8);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK(test, placed.event.job > last);
}

static void t_the_older_job_goes_first_also_from_a_later_row(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    farm_end end = {.node = NODE, .phase = NODEWORK_ENDED, .cause = NODEWORK_CAUSE_EXIT};
    farm_placed placed = {0};
    uint64_t older;
    CHECK(test, farm_open());
    CHECK(test, join(NODE, 1));
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    older = farm_want_job(&demand, NODEWORK_PURE);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_SUSPECT), EVTEST_OK);
    CHECK_EQ_I64(test, farm_report_all(&end), EVTEST_OK);
    farm_list_clear();
    CHECK_EQ_I64(test, farm_report(NODE), EVTEST_OK);
    CHECK(test, farm_want_job(&demand, NODEWORK_PURE) != 0);
    CHECK_EQ_U64(test, farm_book()->jobs[1].number, older);
    CHECK(test, farm_book()->jobs[0].number > older);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_HEALTHY), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_U64(test, placed.event.job, older);
}

static void t_a_job_that_fits_nowhere_lets_the_next_one_pass(ctest_t *test) {
    nodework_demand large = farm_demand(11);
    nodework_demand small = farm_demand(10);
    uint64_t waits;
    uint64_t passes;
    CHECK(test, farm_open());
    waits = farm_want_job(&large, NODEWORK_PURE);
    passes = farm_want_job(&small, NODEWORK_PURE);
    CHECK(test, join(NODE, 10));
    CHECK_EQ_U64(test, farm_open_tries(waits), 0);
    CHECK_EQ_U64(test, farm_open_tries(passes), 1);
}

static void t_a_pure_job_gets_one_second_try_elsewhere_while_its_node_is_away(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    farm_placed placed = {0};
    uint64_t job;
    CHECK(test, farm_open());
    CHECK(test, join(NODE, 10));
    CHECK(test, join(OTHER_NODE, 10));
    CHECK(test, join(OTHER_NODE + 1, 10));
    job = farm_want_job(&demand, NODEWORK_PURE);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_SUSPECT), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_AWAY), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_U64(test, placed.event.job, job);
    CHECK_EQ_U64(test, placed.event.node, OTHER_NODE);
    CHECK_EQ_I64(test, farm_health(OTHER_NODE, NODEWORK_AWAY), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_HEALTHY), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_U64(test, farm_open_tries(job), 2);
}

static void t_an_exclusive_job_gets_none(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    uint64_t job;
    CHECK(test, farm_open());
    CHECK(test, join(NODE, 10));
    CHECK(test, join(OTHER_NODE, 10));
    job = farm_want_job(&demand, NODEWORK_EXCLUSIVE);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_AWAY), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_U64(test, farm_open_tries(job), 1);
}

static void t_folding_the_stored_records_again_gives_the_same_arrivals(ctest_t *test) {
    static nodeplace_arrivals before;
    farm_end end = {.node = NODE, .phase = NODEWORK_ENDED, .cause = NODEWORK_CAUSE_EXIT};
    CHECK(test, farm_open());
    CHECK(test, join(NODE, 2));
    want_jobs(test, 1, 1);
    farm_set_time(2 * SECOND_US);
    want_jobs(test, 2, 2);
    CHECK_EQ_I64(test, farm_report_all(&end), EVTEST_OK);
    before = *farm_arrivals();
    CHECK_EQ_U64(test, before.rows[0].job, 0);
    CHECK_EQ_I64(test, before.rows[1].time_us, 2 * SECOND_US);
    CHECK_EQ_I64(test, evtest_kit_refold(farm_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &before, sizeof before, farm_arrivals(), sizeof before);
}

static void t_a_job_in_the_last_row_of_a_full_book_is_placed(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    farm_placed placed = {0};
    uint64_t last;
    CHECK(test, farm_open());
    want_jobs(test, NODEBOOK_JOBS - 1, 11);
    last = farm_want_job(&demand, NODEWORK_PURE);
    CHECK_EQ_U64(test, farm_book()->jobs[NODEBOOK_JOBS - 1].number, last);
    CHECK(test, join(NODE, 10));
    CHECK_EQ_U64(test, farm_placed_count(), 1);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_U64(test, placed.event.job, last);
}

static void t_all_of_this_holds_for_the_least_loaded_rule(ctest_t *test) {
    static const ctest_fn cases[] = {
        t_one_job_on_an_idle_fleet_is_placed_in_its_own_step, t_a_report_with_32_ends_places_no_job_twice,
        t_a_step_places_the_first_32_of_40_jobs, t_the_older_job_goes_first_also_from_a_later_row,
        t_a_job_that_fits_nowhere_lets_the_next_one_pass, t_a_pure_job_gets_one_second_try_elsewhere_while_its_node_is_away,
        t_an_exclusive_job_gets_none, t_folding_the_stored_records_again_gives_the_same_arrivals,
        t_a_job_in_the_last_row_of_a_full_book_is_placed,
    };
    farm_use_rule(NODEPLACE_LEAST_LOADED);
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) cases[index](test);
}

CTEST_SUITE("nodeplace_place",
            {"one_job_on_an_idle_fleet_is_placed_in_its_own_step", t_one_job_on_an_idle_fleet_is_placed_in_its_own_step},
            {"a_report_with_32_ends_places_no_job_twice", t_a_report_with_32_ends_places_no_job_twice},
            {"a_step_places_the_first_32_of_40_jobs", t_a_step_places_the_first_32_of_40_jobs},
            {"the_older_job_goes_first_also_from_a_later_row", t_the_older_job_goes_first_also_from_a_later_row},
            {"a_job_that_fits_nowhere_lets_the_next_one_pass", t_a_job_that_fits_nowhere_lets_the_next_one_pass},
            {"a_pure_job_gets_one_second_try_elsewhere_while_its_node_is_away",
             t_a_pure_job_gets_one_second_try_elsewhere_while_its_node_is_away},
            {"an_exclusive_job_gets_none", t_an_exclusive_job_gets_none},
            {"folding_the_stored_records_again_gives_the_same_arrivals",
             t_folding_the_stored_records_again_gives_the_same_arrivals},
            {"a_job_in_the_last_row_of_a_full_book_is_placed", t_a_job_in_the_last_row_of_a_full_book_is_placed},
            {"all_of_this_holds_for_the_least_loaded_rule", t_all_of_this_holds_for_the_least_loaded_rule})
