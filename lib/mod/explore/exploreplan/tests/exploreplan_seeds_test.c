#include "ctest/ctest.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

static exploreplan_test_run seed_run;
static uint32_t seen_seeds[256];

static void setup_one_target(void) {
    (void)exploreplan_test_open(&seed_run);
    (void)exploreplan_test_start(&seed_run, 1, 1798100000);
    (void)exploreplan_test_screens(&seed_run, 1);
    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    (void)exploreplan_test_told(&seed_run, &args);
}

static void check_disjoint_draws(ctest_t *test, const exploreplan_seed_range *first,
                                 const exploreplan_seed_range *second) {
    explorepick_row row_one = {.number = first->target, .version = first->version, .next_piece = first->first_piece,
                               .rank = EXPLOREPICK_LIVE, .weight = 1};
    explorepick_row row_two = {.number = second->target, .version = second->version, .next_piece = second->first_piece,
                               .rank = EXPLOREPICK_LIVE, .weight = 1};
    explorepick_table tab_one = {.rows = &row_one, .count = 1};
    explorepick_table tab_two = {.rows = &row_two, .count = 1};
    for (uint32_t idx = 0; idx < 128; idx++) {
        explorepick_choice ch1 = explorepick_next(&tab_one, UINT64_C(0x9E3779B97F4A7C15) * (idx + 1));
        explorepick_choice ch2 = explorepick_next(&tab_two, UINT64_C(0x9E3779B97F4A7C15) * (idx + 1));
        CHECK(test, ch1.found && ch2.found);
        seen_seeds[idx] = ch1.seed;
        seen_seeds[128 + idx] = ch2.seed;
    }
    for (uint32_t left = 0; left < 256; left++) {
        for (uint32_t right = left + 1; right < 256; right++) CHECK(test, seen_seeds[left] != seen_seeds[right]);
    }
}

static exploreplan_seed_range range_at(ctest_t *test, uint16_t node, int64_t sec) {
    exploreplan_seed_range range = {0};
    exploreplan_seed_ask ask = {.version = 1, .now_us = sec * EXPLOREPLAN_MICROS_PER_S, .node = node};
    CHECK(test, exploreplan_take_seeds(exploreplan_test_book(&seed_run), &ask, &range));
    CHECK_EQ_U64(test, range.count, EXPLOREPLAN_SEED_STEP);
    CHECK_EQ_U64(test, range.node, node);
    CHECK(test, range.first_piece + range.count <= EXPLOREPICK_SEEDS);
    return range;
}

static bool are_apart(const exploreplan_seed_range *left, const exploreplan_seed_range *right) {
    return left->first_piece + left->count <= right->first_piece || right->first_piece + right->count <= left->first_piece;
}

static void t_two_machines_never_get_the_same_seeds(ctest_t *test) {
    setup_one_target();
    exploreplan_seed_range first = range_at(test, 1, seed_run.now_s);
    exploreplan_seed_range second = range_at(test, 2, seed_run.now_s);
    CHECK(test, are_apart(&first, &second));
    check_disjoint_draws(test, &first, &second);
    for (int64_t hour = 0; hour < 2 * EXPLOREPLAN_SEED_HOURS; hour++) {
        exploreplan_seed_range last_node = range_at(test, EXPLOREPLAN_SEED_NODES, hour * EXPLOREPLAN_SEED_HOUR_S);
        exploreplan_seed_range first_node = range_at(test, 1, hour * EXPLOREPLAN_SEED_HOUR_S);
        CHECK(test, are_apart(&last_node, &first_node) && are_apart(&last_node, &first));
        CHECK(test, are_apart(&last_node, &second) && are_apart(&first_node, &second));
    }
}

static void t_a_range_holds_until_the_hour_ends(ctest_t *test) {
    int64_t hour_s = INT64_C(1798099200);
    setup_one_target();
    exploreplan_seed_range begin = range_at(test, 3, hour_s);
    exploreplan_seed_range end = range_at(test, 3, hour_s + EXPLOREPLAN_SEED_HOUR_S - 1);
    exploreplan_seed_range next = range_at(test, 3, hour_s + EXPLOREPLAN_SEED_HOUR_S);
    CHECK_EQ_U64(test, begin.first_piece, end.first_piece);
    CHECK_EQ_U64(test, begin.until_us, (hour_s + EXPLOREPLAN_SEED_HOUR_S) * EXPLOREPLAN_MICROS_PER_S);
    CHECK_EQ_U64(test, end.until_us, begin.until_us);
    CHECK(test, are_apart(&begin, &next));
    for (int64_t hour = 1; hour < EXPLOREPLAN_SEED_HOURS; hour++) {
        exploreplan_seed_range later = range_at(test, 3, hour_s + hour * EXPLOREPLAN_SEED_HOUR_S);
        CHECK(test, are_apart(&begin, &later));
    }
}

static void t_a_restart_gives_new_seeds_and_a_replay_the_same(ctest_t *test) {
    setup_one_target();
    int64_t now_s = seed_run.now_s;
    exploreplan_seed_range before = range_at(test, 1, now_s);
    CHECK_EQ_U64(test, evtest_kit_refold(&seed_run.kit), EVTEST_OK);
    exploreplan_seed_range replayed = range_at(test, 1, now_s);
    CHECK_EQ_U64(test, before.first_piece, replayed.first_piece);
    CHECK_EQ_U64(test, exploreplan_test_start(&seed_run, 2, now_s), EVTEST_OK);
    exploreplan_seed_range after = range_at(test, 1, now_s);
    exploreplan_seed_range other = range_at(test, 2, now_s);
    exploreplan_seed_range next_hour = range_at(test, 1, now_s + EXPLOREPLAN_SEED_HOUR_S);
    CHECK(test, are_apart(&before, &after));
    CHECK(test, are_apart(&before, &other));
    CHECK(test, are_apart(&after, &next_hour) && are_apart(&before, &next_hour));
}

static void t_seed_ranges_refuse_what_they_cannot_give(ctest_t *test) {
    exploreplan_seed_range range;
    setup_one_target();
    const exploreplan_book *book = exploreplan_test_book(&seed_run);
    int64_t now_us = seed_run.now_s * EXPLOREPLAN_MICROS_PER_S;
    exploreplan_seed_ask bad_ver = {.version = 0, .now_us = now_us, .node = 1};
    exploreplan_seed_ask missing = {.version = 99, .now_us = now_us, .node = 1};
    exploreplan_seed_ask no_node = {.version = 1, .now_us = now_us, .node = 0};
    exploreplan_seed_ask far_node = {.version = 1, .now_us = now_us, .node = EXPLOREPLAN_SEED_NODES + 1};
    exploreplan_seed_ask no_time = {.version = 1, .now_us = INT64_MIN, .node = 1};
    exploreplan_seed_ask late_time = {.version = 1, .now_us = INT64_MAX, .node = 1};
    CHECK(test, !exploreplan_take_seeds(book, &bad_ver, &range));
    CHECK(test, !exploreplan_take_seeds(book, &missing, &range));
    CHECK(test, !exploreplan_take_seeds(book, &no_node, &range));
    CHECK(test, !exploreplan_take_seeds(book, &far_node, &range));
    CHECK(test, !exploreplan_take_seeds(book, &no_time, &range));
    CHECK(test, !exploreplan_take_seeds(book, &late_time, &range));
}

CTEST_SUITE("exploreplan_seeds",
            {"two_machines_never_get_the_same_seeds", t_two_machines_never_get_the_same_seeds},
            {"a_range_holds_until_the_hour_ends", t_a_range_holds_until_the_hour_ends},
            {"a_restart_gives_new_seeds_and_a_replay_the_same", t_a_restart_gives_new_seeds_and_a_replay_the_same},
            {"seed_ranges_refuse_what_they_cannot_give", t_seed_ranges_refuse_what_they_cannot_give})
