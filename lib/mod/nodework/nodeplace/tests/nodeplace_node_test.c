#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/nodeplace/tests/nodeplace_bench.h"

enum { NODE = 1, OTHER_NODE = 2, SIZE = 10, STEP_JOBS = 32 };

static void want_jobs(ctest_t *test, uint32_t count, const nodework_demand *demand) {
    for (uint32_t index = 0; index < count; index++) CHECK(test, farm_want_job(demand, NODEWORK_EXCLUSIVE) != 0);
}

static void check_figure(ctest_t *test, uint32_t figure) {
    nodework_demand demand = farm_demand(1);
    nodework_demand size = farm_demand(1000);
    farm_set_figure(&demand, figure, 3);
    farm_set_figure(&size, figure, SIZE);
    CHECK(test, farm_open());
    want_jobs(test, STEP_JOBS, &demand);
    CHECK(test, farm_join(NODE, &size));
    CHECK_EQ_U64(test, farm_placed_count(), 3);
    CHECK(test, farm_join(OTHER_NODE, &size));
    CHECK_EQ_U64(test, farm_placed_count(), 3);
    farm_set_figure(&demand, figure, 1);
    want_jobs(test, 2, &demand);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
    want_jobs(test, 1, &demand);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_U64(test, nodebook_places_used(farm_book(), NODE), 4);
    CHECK_EQ_U64(test, nodebook_places_used(farm_book(), OTHER_NODE), 4);
}

static void t_no_node_gets_more_than_its_size(ctest_t *test) {
    for (uint32_t figure = 0; figure < FARM_FIGURES; figure++) check_figure(test, figure);
}

static void t_a_suspect_node_gets_no_work(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    nodework_demand size = farm_demand(SIZE);
    CHECK(test, farm_open());
    farm_set_size(NODE, &size);
    want_jobs(test, 1, &demand);
    CHECK_EQ_I64(test, farm_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_AWAY), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_SUSPECT), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_HEALTHY), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
    CHECK_EQ_I64(test, farm_start(), EVTEST_OK);
    want_jobs(test, 1, &demand);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
}

static void t_a_refusal_for_room_waits_for_the_next_report(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    nodework_demand size = farm_demand(SIZE);
    farm_placed placed = {0};
    CHECK(test, farm_open());
    CHECK(test, farm_join(NODE, &size));
    want_jobs(test, 1, &demand);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_I64(test, farm_refuse(placed.seq, NODE, NODEWORK_CLOSED), EVTEST_OK);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_I64(test, farm_refuse(placed.seq, NODE, NODEWORK_NO_ROOM), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    want_jobs(test, 1, &demand);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    CHECK_EQ_I64(test, farm_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 2);
}

static void t_a_node_that_wants_no_new_work_gets_none(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    nodework_demand size = farm_demand(SIZE);
    CHECK(test, farm_open());
    farm_set_closed(NODE, true);
    CHECK(test, farm_join(NODE, &size));
    want_jobs(test, 1, &demand);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    farm_set_closed(NODE, false);
    CHECK_EQ_I64(test, farm_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
}

static void t_an_ended_try_keeps_its_place_until_the_node_forgets_it(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    nodework_demand size = farm_demand(1000);
    farm_end end = {.node = NODE, .phase = NODEWORK_ENDED, .cause = NODEWORK_CAUSE_EXIT};
    CHECK(test, farm_open());
    CHECK(test, farm_join(NODE, &size));
    want_jobs(test, NODEWORK_TRIES_MOST + 5, &demand);
    CHECK_EQ_U64(test, nodebook_places_used(farm_book(), NODE), NODEWORK_TRIES_MOST);
    CHECK_EQ_I64(test, farm_report_all(&end), EVTEST_OK);
    CHECK_EQ_U64(test, nodebook_room_used(farm_book(), NODE).memory_bytes, 0);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    farm_list_clear();
    CHECK_EQ_I64(test, farm_report(NODE), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), 5);
}

static void t_a_node_holds_at_most_32_tries(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    nodework_demand size = farm_demand(1000);
    CHECK(test, farm_open());
    CHECK(test, farm_join(NODE, &size));
    want_jobs(test, 5, &demand);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_SUSPECT), EVTEST_OK);
    want_jobs(test, STEP_JOBS, &demand);
    CHECK_EQ_I64(test, farm_health(NODE, NODEWORK_HEALTHY), EVTEST_OK);
    CHECK_EQ_U64(test, farm_placed_count(), NODEWORK_TRIES_MOST - 5);
}

static void check_shrunk(ctest_t *test, uint32_t figure) {
    nodework_demand demand = farm_demand(4);
    nodework_demand size = farm_demand(SIZE);
    farm_end running = {.node = NODE, .phase = NODEWORK_RUNNING};
    CHECK(test, farm_open());
    CHECK(test, farm_join(NODE, &size));
    want_jobs(test, 2, &demand);
    farm_set_figure(&size, figure, 5);
    farm_set_size(NODE, &size);
    CHECK_EQ_I64(test, farm_report_all(&running), EVTEST_OK);
    demand = farm_demand(1);
    want_jobs(test, 1, &demand);
    CHECK_EQ_U64(test, farm_placed_count(), 0);
    farm_set_figure(&demand, figure, 0);
    want_jobs(test, 1, &demand);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
}

static void t_a_node_that_shrinks_below_its_work_gets_no_more_of_it(ctest_t *test) {
    for (uint32_t figure = 0; figure < FARM_FIGURES; figure++) check_shrunk(test, figure);
}

static void t_the_last_node_of_the_table_gets_work(ctest_t *test) {
    nodework_demand demand = farm_demand(1);
    nodework_demand size = farm_demand(SIZE);
    farm_placed placed = {0};
    CHECK(test, farm_open());
    CHECK(test, farm_join(NODEBOOK_NODES - 1, &size));
    want_jobs(test, 1, &demand);
    CHECK_EQ_U64(test, farm_placed_count(), 1);
    CHECK(test, farm_placed_at(0, &placed));
    CHECK_EQ_U64(test, placed.event.node, NODEBOOK_NODES - 1);
}

static void t_all_of_this_holds_for_the_least_loaded_rule(ctest_t *test) {
    static const ctest_fn cases[] = {
        t_no_node_gets_more_than_its_size, t_a_suspect_node_gets_no_work, t_a_refusal_for_room_waits_for_the_next_report,
        t_a_node_that_wants_no_new_work_gets_none, t_an_ended_try_keeps_its_place_until_the_node_forgets_it,
        t_a_node_holds_at_most_32_tries, t_a_node_that_shrinks_below_its_work_gets_no_more_of_it,
        t_the_last_node_of_the_table_gets_work,
    };
    farm_use_rule(NODEPLACE_LEAST_LOADED);
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) cases[index](test);
}

CTEST_SUITE("nodeplace_node", {"no_node_gets_more_than_its_size", t_no_node_gets_more_than_its_size},
            {"a_suspect_node_gets_no_work", t_a_suspect_node_gets_no_work},
            {"a_refusal_for_room_waits_for_the_next_report", t_a_refusal_for_room_waits_for_the_next_report},
            {"a_node_that_wants_no_new_work_gets_none", t_a_node_that_wants_no_new_work_gets_none},
            {"an_ended_try_keeps_its_place_until_the_node_forgets_it",
             t_an_ended_try_keeps_its_place_until_the_node_forgets_it},
            {"a_node_holds_at_most_32_tries", t_a_node_holds_at_most_32_tries},
            {"a_node_that_shrinks_below_its_work_gets_no_more_of_it", t_a_node_that_shrinks_below_its_work_gets_no_more_of_it},
            {"the_last_node_of_the_table_gets_work", t_the_last_node_of_the_table_gets_work},
            {"all_of_this_holds_for_the_least_loaded_rule", t_all_of_this_holds_for_the_least_loaded_rule})
