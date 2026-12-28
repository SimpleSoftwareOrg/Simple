#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static void t_weekly_plain_held(ctest_t *test) {
    advice_run_followed_pairs(test, "Q", "s~");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_plain_held");
}
static void t_weekly_plain_limit(ctest_t *test) {
    advice_run_followed_pairs(test, "Q", "<");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_plain_limit");
}
static void t_weekly_plain_word(ctest_t *test) {
    advice_run_followed_pairs(test, "Q", "q");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_plain_word");
}
static void t_weekly_plain_place_changed(ctest_t *test) {
    advice_run_followed_pairs(test, "Q", "V");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_plain_place_changed");
}
static void t_weekly_plain_place_gone(ctest_t *test) {
    advice_run_followed_pairs(test, "Q", "d");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_plain_place_gone");
}
static void t_weekly_neighbour_held(ctest_t *test) {
    advice_run_followed_pairs(test, "QN", "s~");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_neighbour_held");
}
static void t_weekly_neighbour_limit(ctest_t *test) {
    advice_run_followed_pairs(test, "QN", "<");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_neighbour_limit");
}
static void t_weekly_neighbour_word(ctest_t *test) {
    advice_run_followed_pairs(test, "QN", "q");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_neighbour_word");
}
static void t_weekly_neighbour_place_changed(ctest_t *test) {
    advice_run_followed_pairs(test, "QN", "V");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_neighbour_place_changed");
}
static void t_weekly_neighbour_place_gone(ctest_t *test) {
    advice_run_followed_pairs(test, "QN", "d");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_neighbour_place_gone");
}
static void t_weekly_batch_held(ctest_t *test) {
    advice_run_followed_pairs(test, "QB", "s~");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_batch_held");
}
static void t_weekly_batch_limit(ctest_t *test) {
    advice_run_followed_pairs(test, "QB", "<");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_batch_limit");
}
static void t_weekly_batch_word(ctest_t *test) {
    advice_run_followed_pairs(test, "QB", "q");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_batch_word");
}
static void t_weekly_batch_place_changed(ctest_t *test) {
    advice_run_followed_pairs(test, "QB", "V");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_batch_place_changed");
}
static void t_weekly_batch_place_gone(ctest_t *test) {
    advice_run_followed_pairs(test, "QB", "d");
    advice_case_done(test, ADVICE_PROGRAM_WEEKLY, "weekly_batch_place_gone");
}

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
