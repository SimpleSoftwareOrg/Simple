#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

static exploreplan_test_run rep_run;
static exploreplan_book saved_plan;

enum { RANDOM_KINDS = 9, RANDOM_STEPS = 600 };

static uint32_t next_rand(uint32_t *seed) {
    uint32_t val = *seed;
    val ^= val << 13;
    val ^= val >> 17;
    val ^= val << 5;
    *seed = val;
    return val;
}

static void t_a_replay_gives_the_same_table(ctest_t *test) {
    (void)exploreplan_test_open(&rep_run);
    (void)exploreplan_test_start(&rep_run, 1, 1798100000);
    (void)exploreplan_test_screens(&rep_run, 1);

    exploreplan_test_told_args shop = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    exploreplan_test_told_args till = {.source = 2, .project = 3, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 2, .name = "till"};
    CHECK_EQ_U64(test, exploreplan_test_told(&rep_run, &shop), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_told(&rep_run, &till), EVTEST_OK);
    exploreplan_test_tally_args tal = {.version = 1, .target = 1, .pieces = 10, .dull_pieces = 10};
    CHECK_EQ_U64(test, exploreplan_test_tally(&rep_run, &tal), EVTEST_OK);
    exploreplan_test_rested_args rst = {.version = 2, .target = 2, .until_us = 1798105000LL * EXPLOREPLAN_MICROS_PER_S};
    CHECK_EQ_U64(test, exploreplan_test_rested(&rep_run, &rst), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_case_opened(&rep_run, 1, 1, 500), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rep_run, 2, 0, EXPLORE_CALLER_PERSON), EVTEST_OK);
    rep_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_screens(&rep_run, 2), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_tick(&rep_run, rep_run.now_s + EXPLOREPLAN_DAY_S), EVTEST_OK);

    memcpy(&saved_plan, exploreplan_test_book(&rep_run), sizeof saved_plan);
    CHECK_EQ_U64(test, evtest_kit_refold(&rep_run.kit), EVTEST_OK);
    CHECK_EQ_MEM(test, exploreplan_test_book(&rep_run), sizeof saved_plan, &saved_plan, sizeof saved_plan);
}

static void check_one_path(ctest_t *test) {
    exploreplan_book *after = &rep_run.scratch.after;
    const exploreplan_book *book = exploreplan_test_book(&rep_run);
    after->wake_s = book->wake_s;
    after->refused_count = book->refused_count;
    after->last_refused_reason = book->last_refused_reason;
    CHECK(test, memcmp(after, book, sizeof *book) == 0);
}

static void step_random_event(uint32_t *seed, uint32_t pick) {
    uint32_t target = (next_rand(seed) % 4) + 1;
    uint64_t version = (next_rand(seed) % 40) + 1;
    exploreplan_test_rested_args rest = {.version = version, .target = target,
                                         .until_us = (rep_run.now_s + 900) * EXPLOREPLAN_MICROS_PER_S};
    exploreplan_test_closed_args closed = {.case_num = 10, .target = target, .version = version, .cause = 500};
    if (pick == 6) (void)exploreplan_test_rested(&rep_run, &rest);
    else if (pick == 4) (void)exploreplan_test_switch(&rep_run, target, (uint8_t)(version % 2), version % 5 == 0 ? 2 : 1);
    else if (pick == 7) (void)exploreplan_test_case_opened(&rep_run, target, version, 500);
    else (void)exploreplan_test_case_closed(&rep_run, &closed);
}

static void step_random(ctest_t *test, uint32_t *seed) {
    char name[16];
    uint32_t pick = next_rand(seed) % RANDOM_KINDS;
    if (pick == 0 || pick == 1) {
        uint32_t idx = next_rand(seed) % 8;
        exploreplan_test_format_name(name, idx);
        exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                           .what = (uint8_t)((next_rand(seed) % 5) + 1),
                                           .has_screen = (uint8_t)(next_rand(seed) % 3),
                                           .source_system = EXPLORE_SOURCE_LANDING,
                                           .app_mark = (uint8_t)((next_rand(seed) % 10) + 1), .name = name};
        CHECK_EQ_U64(test, exploreplan_test_told(&rep_run, &args), EVTEST_OK);
        check_one_path(test);
    } else if (pick == 2) {
        exploreplan_test_tally_args tal = {.version = (next_rand(seed) % 6) + 1,
                                           .target = (next_rand(seed) % 4) + 1,
                                           .pieces = 5, .dull_pieces = 5};
        (void)exploreplan_test_tally(&rep_run, &tal);
    } else if (pick == 3) {
        CHECK_EQ_U64(test, exploreplan_test_screens(&rep_run, (uint8_t)((next_rand(seed) % 4) + 1)), EVTEST_OK);
        check_one_path(test);
    } else if (pick == 5) {
        CHECK_EQ_U64(test, exploreplan_test_tick(&rep_run, rep_run.now_s + 300), EVTEST_OK);
        check_one_path(test);
    } else {
        step_random_event(seed, pick);
    }
}

static void t_random_events_refold_identically(ctest_t *test) {
    uint32_t seed = 0x1509CAFEu;
    (void)exploreplan_test_open(&rep_run);
    (void)exploreplan_test_start(&rep_run, 1, 1798100000);
    (void)exploreplan_test_screens(&rep_run, 1);
    for (uint32_t idx = 0; idx < RANDOM_STEPS; idx++) step_random(test, &seed);
    memcpy(&saved_plan, exploreplan_test_book(&rep_run), sizeof saved_plan);
    CHECK_EQ_U64(test, evtest_kit_refold(&rep_run.kit), EVTEST_OK);
    CHECK_EQ_MEM(test, exploreplan_test_book(&rep_run), sizeof saved_plan, &saved_plan, sizeof saved_plan);
}

CTEST_SUITE("exploreplan_replay",
            {"a_replay_gives_the_same_table", t_a_replay_gives_the_same_table},
            {"random_events_refold_identically", t_random_events_refold_identically})
