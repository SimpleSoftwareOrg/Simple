#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static void t_weekly_plain_held(ctest_t *test) { advice_run_followed_pairs(test, "Q", "s~"); }
static void t_weekly_plain_limit(ctest_t *test) { advice_run_followed_pairs(test, "Q", "<"); }
static void t_weekly_plain_word(ctest_t *test) { advice_run_followed_pairs(test, "Q", "q"); }
static void t_weekly_plain_place_changed(ctest_t *test) { advice_run_followed_pairs(test, "Q", "V"); }
static void t_weekly_plain_place_gone(ctest_t *test) { advice_run_followed_pairs(test, "Q", "d"); }
static void t_weekly_neighbour_held(ctest_t *test) { advice_run_followed_pairs(test, "QN", "s~"); }
static void t_weekly_neighbour_limit(ctest_t *test) { advice_run_followed_pairs(test, "QN", "<"); }
static void t_weekly_neighbour_word(ctest_t *test) { advice_run_followed_pairs(test, "QN", "q"); }
static void t_weekly_neighbour_place_changed(ctest_t *test) { advice_run_followed_pairs(test, "QN", "V"); }
static void t_weekly_neighbour_place_gone(ctest_t *test) { advice_run_followed_pairs(test, "QN", "d"); }
static void t_weekly_batch_held(ctest_t *test) { advice_run_followed_pairs(test, "QB", "s~"); }
static void t_weekly_batch_limit(ctest_t *test) { advice_run_followed_pairs(test, "QB", "<"); }
static void t_weekly_batch_word(ctest_t *test) { advice_run_followed_pairs(test, "QB", "q"); }
static void t_weekly_batch_place_changed(ctest_t *test) { advice_run_followed_pairs(test, "QB", "V"); }
static void t_weekly_batch_place_gone(ctest_t *test) { advice_run_followed_pairs(test, "QB", "d"); }

CTEST_SUITE("posting_advice_weekly",
            {"weekly_plain_held", t_weekly_plain_held},
            {"weekly_plain_limit", t_weekly_plain_limit},
            {"weekly_plain_word", t_weekly_plain_word},
            {"weekly_plain_place_changed", t_weekly_plain_place_changed},
            {"weekly_plain_place_gone", t_weekly_plain_place_gone},
            {"weekly_neighbour_held", t_weekly_neighbour_held},
            {"weekly_neighbour_limit", t_weekly_neighbour_limit},
            {"weekly_neighbour_word", t_weekly_neighbour_word},
            {"weekly_neighbour_place_changed", t_weekly_neighbour_place_changed},
            {"weekly_neighbour_place_gone", t_weekly_neighbour_place_gone},
            {"weekly_batch_held", t_weekly_batch_held},
            {"weekly_batch_limit", t_weekly_batch_limit},
            {"weekly_batch_word", t_weekly_batch_word},
            {"weekly_batch_place_changed", t_weekly_batch_place_changed},
            {"weekly_batch_place_gone", t_weekly_batch_place_gone})
