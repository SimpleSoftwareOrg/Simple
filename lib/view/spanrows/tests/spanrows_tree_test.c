#include "ctest/ctest.h"
#include "lib/view/spanrows/tests/spanrows_kit.h"

enum { TREE_TAP = 9, TREE_TAP_START = 5000000, TREE_STORE = 7 };

typedef struct tree_step {
    uint64_t key;
    uint64_t cause;
    uint64_t start;
    uint64_t end;
    const char *name;
} tree_step;

static const tree_step tree_tap[TREE_TAP] = {{1, 0, 0, 142000, "tap"},          {2, 1, 100, 16100, "first reaction"},  {3, 1, 16100, 128000, "answer"},
                                             {4, 3, 16000, 40000, "network"},   {5, 3, 30000, 112000, "server"},        {6, 5, 31000, 33000, "waiting"},
                                             {7, 5, 33000, 111000, "orders.add"}, {8, 7, 40000, 105000, "store"},       {9, 1, 128000, 142000, "drawn"}};

static const char tree_tap_rows[] = "0 1 0-142000 142000 8 1 tap\n"
                                    "1 2 100-16100 16000 0 1 first reaction\n"
                                    "1 3 16100-128000 111900 8 1 answer\n"
                                    "2 4 16100-40100 24000 4 1 network\n"
                                    "2 5 30000-112000 82000 8 1 server\n"
                                    "3 6 31000-33000 2000 0 1 waiting\n"
                                    "3 7 33000-111000 78000 8 1 orders.add\n"
                                    "4 8 40000-105000 65000 8 1 store\n"
                                    "1 9 128000-142000 14000 0 1 drawn";

static void tree_tap_check(ctest_t *test) {
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, TREE_TAP);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, TREE_TAP), tree_tap_rows);
    CHECK_EQ_U64(test, spanrows_kit_rows.unit, SPANROWS_MICROSECONDS);
    CHECK_EQ_U64(test, spanrows_kit_rows.from, 0);
    CHECK_EQ_U64(test, spanrows_kit_rows.until, 142000);
    CHECK_EQ_U64(test, spanrows_kit_rows.rings, 0);
    for (uint32_t index = 0; index < TREE_TAP; index++) {
        CHECK_EQ_U64(test, spanrows_kit_rows.rows[index].result, index == TREE_STORE ? SPANROWS_FAULT : SPANROWS_GOOD);
    }
}

static void tree_tap_add(uint32_t index) {
    const tree_step *step = &tree_tap[index];
    spanrows_span *span = spanrows_kit_add(step->key, step->cause, TREE_TAP_START + step->start, TREE_TAP_START + step->end);
    span->name = core_str_from_cstr(step->name);
    if (index == TREE_STORE) span->result = SPANROWS_FAULT;
}

static void t_a_tap_over_browser_server_and_store(ctest_t *test) {
    spanrows_kit_clear();
    for (uint32_t index = 0; index < TREE_TAP; index++) tree_tap_add(index);
    tree_tap_check(test);
    spanrows_kit_clear();
    for (uint32_t index = TREE_TAP; index > 0; index--) tree_tap_add(index - 1);
    tree_tap_check(test);
}

static void t_a_cause_that_is_missing_is_named(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 99, 10, 20);
    (void)spanrows_kit_add(2, 0, 5, 8);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, 2);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 2), "0 2 0-3 3 0 1 step\n0 1 5-15 10 9 1 step");
}

static void t_a_ring_ends_and_is_named(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 3, 50, 60);
    (void)spanrows_kit_add(2, 1, 20, 40);
    (void)spanrows_kit_add(3, 2, 30, 45);
    (void)spanrows_kit_add(4, 4, 10, 15);
    (void)spanrows_kit_add(5, 2, 70, 80);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.rings, 2);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, 5);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 5),
                 "0 4 0-5 5 2 1 step\n0 2 10-30 20 10 1 step\n1 3 20-35 15 8 1 step\n2 1 40-50 10 8 1 step\n1 5 60-70 10 0 1 step");
}

static void t_the_first_of_a_ring_with_one_start_stands_on_top(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(5, 6, 10, 20);
    (void)spanrows_kit_add(6, 7, 10, 20);
    (void)spanrows_kit_add(7, 5, 10, 20);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.rings, 1);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 3), "0 5 0-10 10 10 1 step\n1 7 0-10 10 8 1 step\n2 6 0-10 10 8 1 step");
}

static void t_a_child_before_its_cause_is_moved(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 100, 200);
    (void)spanrows_kit_add(2, 1, 90, 130);
    (void)spanrows_kit_add(3, 2, 95, 96);
    (void)spanrows_kit_add(4, 1, 100, 110);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 4), "0 1 0-100 100 8 1 step\n1 2 0-40 40 12 1 step\n2 3 0-1 1 12 1 step\n1 4 0-10 10 0 1 step");
}

static void t_a_running_span_lasts_until_now(ctest_t *test) {
    spanrows_kit_clear();
    spanrows_kit_add(1, 0, 100, 0)->result = SPANROWS_RUNNING;
    spanrows_kit_add(2, 0, 900, 0)->result = SPANROWS_RUNNING;
    CHECK_EQ_U64(test, spanrows_kit_look(700).status, SPANROWS_READY);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 2), "0 1 0-600 600 8 1 step\n0 2 800-800 0 0 1 step");
    CHECK_EQ_U64(test, spanrows_kit_rows.rows[0].result, SPANROWS_RUNNING);
    CHECK_EQ_U64(test, spanrows_kit_rows.rows[1].result, SPANROWS_RUNNING);
}

static void t_on_a_tie_the_first_child_is_slowest(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 0, 100);
    (void)spanrows_kit_add(2, 1, 0, 50);
    (void)spanrows_kit_add(3, 1, 50, 100);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 3), "0 1 0-100 100 8 1 step\n1 2 0-50 50 8 1 step\n1 3 50-100 50 0 1 step");
}

static void t_nested_time_counts_once(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 0, 100);
    (void)spanrows_kit_add(2, 1, 0, 60);
    (void)spanrows_kit_add(3, 1, 60, 100);
    (void)spanrows_kit_add(4, 3, 60, 100);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 4),
                 "0 1 0-100 100 8 1 step\n1 2 0-60 60 8 1 step\n1 3 60-100 40 0 1 step\n2 4 60-100 40 0 1 step");
}

static void t_later_work_counts_for_its_cause(ctest_t *test) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 0, 100);
    (void)spanrows_kit_add(2, 1, 0, 50);
    (void)spanrows_kit_add(3, 1, 0, 10);
    (void)spanrows_kit_add(4, 3, 40, 70);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 4),
                 "0 1 0-100 100 8 1 step\n1 2 0-50 50 0 1 step\n1 3 0-10 10 8 1 step\n2 4 40-70 30 8 1 step");
}

static void t_equal_starts_keep_their_order(ctest_t *test) {
    static const uint64_t keys[] = {1, 7, 5, 6};
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 0, 9);
    for (uint32_t index = 1; index < 4; index++) (void)spanrows_kit_add(keys[index], 1, 3, 4);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, 4);
    for (uint32_t index = 0; index < 4; index++) CHECK_EQ_U64(test, spanrows_kit_rows.rows[index].key, keys[index]);
}

CTEST_SUITE("spanrows_tree", {"a_tap_over_browser_server_and_store", t_a_tap_over_browser_server_and_store},
            {"a_cause_that_is_missing_is_named", t_a_cause_that_is_missing_is_named}, {"a_ring_ends_and_is_named", t_a_ring_ends_and_is_named},
            {"the_first_of_a_ring_with_one_start_stands_on_top", t_the_first_of_a_ring_with_one_start_stands_on_top},
            {"a_child_before_its_cause_is_moved", t_a_child_before_its_cause_is_moved},
            {"a_running_span_lasts_until_now", t_a_running_span_lasts_until_now},
            {"on_a_tie_the_first_child_is_slowest", t_on_a_tie_the_first_child_is_slowest},
            {"nested_time_counts_once", t_nested_time_counts_once}, {"later_work_counts_for_its_cause", t_later_work_counts_for_its_cause},
            {"equal_starts_keep_their_order", t_equal_starts_keep_their_order})
