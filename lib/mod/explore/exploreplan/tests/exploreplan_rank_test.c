#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

static exploreplan_test_run rank_run;
static exploreplan_test_target_out rank_out;
static explorepick_row rank_picks[4];

static void open_with_screens(int64_t sec) {
    (void)exploreplan_test_open(&rank_run);
    (void)exploreplan_test_start(&rank_run, 1, sec);
    (void)exploreplan_test_screens(&rank_run, 1);
    (void)exploreplan_test_switch(&rank_run, 0, 1, EXPLORE_CALLER_PERSON);
}

static evtest_rc tell_shop(uint8_t what, uint8_t mark) {
    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = what, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = mark, .name = "shop"};
    return exploreplan_test_told(&rank_run, &args);
}

static uint8_t rank_of_version(uint64_t version) {
    const exploreplan_row *row = exploreplan_find_row_by_version(exploreplan_test_book(&rank_run), version);
    return exploreplan_rank_of(row, rank_run.now_s * EXPLOREPLAN_MICROS_PER_S, true);
}

static uint32_t fill_four(void) {
    exploreplan_pick_out pick = {.rows = rank_picks, .cap = 4,
                                 .now_us = rank_run.now_s * EXPLOREPLAN_MICROS_PER_S, .time_known = true};
    return exploreplan_fill_pick(exploreplan_test_book(&rank_run), &pick);
}

static void t_r11_a_landed_change_comes_first_for_a_day(ctest_t *test) {
    int64_t start_s = 1798100000;
    open_with_screens(start_s);
    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &args), EVTEST_OK);
    CHECK(test, exploreplan_test_last_target(&rank_run, &rank_out));
    CHECK_EQ_U64(test, rank_out.target.rank, EXPLORE_RANK_NEW);
    CHECK_EQ_U64(test, rank_out.target.why, EXPLORE_TARGET_FIRST_SEEN);

    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s + EXPLOREPLAN_DAY_S - 1), EVTEST_OK);
    const exploreplan_row *row = exploreplan_find_row_by_version(exploreplan_test_book(&rank_run), 1);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, exploreplan_rank_of(row, rank_run.now_s * EXPLOREPLAN_MICROS_PER_S, true), EXPLORE_RANK_NEW);

    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s + EXPLOREPLAN_DAY_S), EVTEST_OK);
    row = exploreplan_find_row_by_version(exploreplan_test_book(&rank_run), 1);
    CHECK_EQ_U64(test, row->pick.rank, EXPLORE_RANK_REST);
    CHECK(test, exploreplan_test_last_target(&rank_run, &rank_out));
    CHECK_EQ_U64(test, rank_out.target.rank, EXPLORE_RANK_REST);
    CHECK_EQ_U64(test, rank_out.target.why, EXPLORE_TARGET_OTHER_RANK);
}

static void t_r11_release_and_live_after_day(ctest_t *test) {
    int64_t start_s = 1798100000;
    open_with_screens(start_s);
    exploreplan_test_told_args land = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &land), EVTEST_OK);
    exploreplan_test_told_args rel = land;
    rel.what = EXPLORE_TOLD_RELEASE;
    rel.source_system = EXPLORE_SOURCE_RELEASE;
    rel.good_version = 40;
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &rel), EVTEST_OK);
    const exploreplan_row *row = exploreplan_find_row_by_version(exploreplan_test_book(&rank_run), 1);
    CHECK_EQ_U64(test, row->pick.rank, EXPLORE_RANK_NEW);

    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s + EXPLOREPLAN_DAY_S), EVTEST_OK);
    row = exploreplan_find_row_by_version(exploreplan_test_book(&rank_run), 1);
    CHECK_EQ_U64(test, row->pick.rank, EXPLORE_RANK_RELEASE);
    CHECK_EQ_U64(test, row->good_version, 40);

    exploreplan_test_told_args live = {.source = 2, .project = 3, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 2, .name = "till"};
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &live), EVTEST_OK);
    const exploreplan_row *till = exploreplan_find_row_by_version(exploreplan_test_book(&rank_run), 2);
    CHECK_EQ_U64(test, till->pick.rank, EXPLORE_RANK_LIVE);
    CHECK_EQ_U64(test, till->live, 1);
}

static void t_a_version_that_is_gone_is_not_explored(ctest_t *test) {
    open_with_screens(1798100000);
    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &args), EVTEST_OK);
    rank_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    args.what = EXPLORE_TOLD_GONE;
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &args), EVTEST_OK);
    CHECK(test, exploreplan_test_last_target(&rank_run, &rank_out));
    CHECK_EQ_U64(test, rank_out.target.is_on, 0);
    CHECK_EQ_U64(test, rank_out.target.rank, EXPLORE_RANK_REST);
    CHECK_EQ_U64(test, rank_out.target.why, EXPLORE_TARGET_GONE);
    CHECK_EQ_U64(test, rank_out.target.live, 0);
    CHECK_EQ_U64(test, fill_four(), 0);
    CHECK_EQ_U64(test, exploreplan_row_count(exploreplan_test_book(&rank_run)), 0);
}

static void setup_two_live(ctest_t *test) {
    exploreplan_test_told_args one = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                      .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                      .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    exploreplan_test_told_args two = one;
    two.app_mark = 2;
    open_with_screens(1798100000);
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &one), EVTEST_OK);
    rank_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &two), EVTEST_OK);
}

static void t_not_live_is_still_explored_and_several_live(ctest_t *test) {
    exploreplan_test_told_args stop = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_NOT_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    setup_two_live(test);
    const exploreplan_book *book = exploreplan_test_book(&rank_run);
    CHECK_EQ_U64(test, exploreplan_find_row_by_version(book, 1)->live, 1);
    CHECK_EQ_U64(test, exploreplan_find_row_by_version(book, 2)->live, 1);
    rank_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &stop), EVTEST_OK);
    CHECK(test, exploreplan_test_last_target(&rank_run, &rank_out));
    CHECK_EQ_U64(test, rank_out.target.is_on, 1);
    CHECK_EQ_U64(test, rank_out.target.live, 0);
    CHECK_EQ_U64(test, rank_out.target.rank, EXPLORE_RANK_REST);
    CHECK_EQ_U64(test, rank_out.target.why, EXPLORE_TARGET_LIVE);
    CHECK_EQ_U64(test, fill_four(), 2);
    CHECK(test, !rank_picks[0].paused);
    CHECK(test, !rank_picks[1].paused);
}

static void t_rested_pauses_until_deadline(ctest_t *test) {
    explore_refused refused;
    open_with_screens(1798100000);
    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &args), EVTEST_OK);
    exploreplan_test_rested_args bad = {.version = 99, .until_us = (rank_run.now_s + 300) * EXPLOREPLAN_MICROS_PER_S,
                                        .target = 1};
    CHECK_EQ_U64(test, exploreplan_test_rested(&rank_run, &bad), EVTEST_OK);
    CHECK(test, exploreplan_test_last_refused(&rank_run, NULL, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_VERSION_NOT_KNOWN);

    exploreplan_test_rested_args good = bad;
    good.version = 1;
    CHECK_EQ_U64(test, exploreplan_test_rested(&rank_run, &good), EVTEST_OK);
    CHECK_EQ_U64(test, fill_four(), 1);
    CHECK(test, rank_picks[0].paused);
    good.until_us -= 200 * EXPLOREPLAN_MICROS_PER_S;
    CHECK_EQ_U64(test, exploreplan_test_rested(&rank_run, &good), EVTEST_OK);
    rank_run.now_s += 299;
    CHECK(test, fill_four() == 1 && rank_picks[0].paused);
    rank_run.now_s += 1;
    CHECK_EQ_U64(test, fill_four(), 1);
    CHECK(test, !rank_picks[0].paused);
}

static void t_deferred_expiry_emits_told_zero(ctest_t *test) {
    int64_t start_s = 1798100000;
    open_with_screens(start_s);
    exploreplan_test_told_args land = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &land), EVTEST_OK);

    rank_run.now_s = start_s + EXPLOREPLAN_DAY_S - 100;
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_LIVE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&rank_run, EXPLOREPLAN_BIND_TARGET), 2);

    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s + EXPLOREPLAN_DAY_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s + EXPLOREPLAN_DAY_S + 500), EVTEST_OK);
    CHECK(test, exploreplan_test_last_target(&rank_run, &rank_out));
    CHECK_EQ_U64(test, rank_out.target.rank, EXPLORE_RANK_LIVE);
    CHECK_EQ_U64(test, rank_out.target.why, EXPLORE_TARGET_OTHER_RANK);
    CHECK_EQ_U64(test, rank_out.target.told, 0);
}

static void t_nothing_runs_before_a_person_switches_it_on(ctest_t *test) {
    (void)exploreplan_test_open(&rank_run);
    (void)exploreplan_test_start(&rank_run, 1, 1798100000);
    (void)exploreplan_test_screens(&rank_run, 1);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_LIVE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, fill_four(), 1);
    CHECK(test, rank_picks[0].paused);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rank_run, 0, 1, EXPLORE_CALLER_PROGRAM), EVTEST_OK);
    CHECK(test, fill_four() == 1 && rank_picks[0].paused);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rank_run, 0, 1, EXPLORE_CALLER_PERSON), EVTEST_OK);
    CHECK(test, fill_four() == 1 && !rank_picks[0].paused);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rank_run, 0, 0, EXPLORE_CALLER_PROGRAM), EVTEST_OK);
    CHECK(test, fill_four() == 1 && rank_picks[0].paused);
}

static void t_a_held_target_is_paused_until_a_person_lets_it_go(ctest_t *test) {
    open_with_screens(1798100000);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_LIVE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rank_run, 1, 0, EXPLORE_CALLER_PROGRAM), EVTEST_OK);
    CHECK(test, fill_four() == 1 && rank_picks[0].paused);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rank_run, 0, 0, EXPLORE_CALLER_PERSON), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rank_run, 1, 1, EXPLORE_CALLER_PERSON), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rank_run, 0, 1, EXPLORE_CALLER_PERSON), EVTEST_OK);
    CHECK(test, fill_four() == 1 && rank_picks[0].paused);
    CHECK_EQ_U64(test, exploreplan_test_switch(&rank_run, 1, 1, EXPLORE_CALLER_PERSON), EVTEST_OK);
    CHECK(test, fill_four() == 1 && !rank_picks[0].paused);
}

static void t_live_ends_the_release_step(ctest_t *test) {
    open_with_screens(1798100000);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_RELEASE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, rank_of_version(1), EXPLORE_RANK_RELEASE);
    rank_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_LIVE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, rank_of_version(1), EXPLORE_RANK_LIVE);
    CHECK(test, exploreplan_test_last_target(&rank_run, &rank_out));
    CHECK_EQ_U64(test, rank_out.target.rank, EXPLORE_RANK_LIVE);
    CHECK_EQ_U64(test, rank_out.target.live, 1);
}

static void t_not_live_inside_the_day_stays_rank_one(ctest_t *test) {
    int64_t start_s = 1798100000;
    open_with_screens(start_s);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_CHANGED, 1), EVTEST_OK);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_LIVE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_NOT_LIVE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, rank_of_version(1), EXPLORE_RANK_NEW);
    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s + EXPLOREPLAN_DAY_S), EVTEST_OK);
    CHECK_EQ_U64(test, rank_of_version(1), EXPLORE_RANK_REST);
}

static void t_a_word_that_changes_nothing_writes_nothing(ctest_t *test) {
    open_with_screens(1798100000);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_CHANGED, 1), EVTEST_OK);
    rank_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, rank_run.now_s), EVTEST_OK);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_RELEASE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_CHANGED, 1), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&rank_run, EXPLOREPLAN_BIND_TARGET), 1);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_LIVE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&rank_run, EXPLOREPLAN_BIND_TARGET), 2);
}

static void t_another_good_version_is_told(ctest_t *test) {
    open_with_screens(1798100000);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_LIVE, 1), EVTEST_OK);
    rank_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    exploreplan_test_told_args args = {.good_version = 7, .source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&rank_run, &args), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_records(&rank_run, 1, 1), 2);
    CHECK(test, exploreplan_test_last_target(&rank_run, &rank_out));
    CHECK_EQ_U64(test, rank_out.target.good_version, 7);
    CHECK_EQ_U64(test, rank_out.target.why, EXPLORE_TARGET_OTHER_WEIGHT);
}

static void t_a_change_at_an_unknown_time_ends_too(ctest_t *test) {
    unsigned char buf[sizeof(explore_version_told) + 4];
    int64_t start_s = 1798200000;
    explore_version_told told;
    open_with_screens(1798100000);
    memset(&told, 0, sizeof told);
    told.project = 2;
    told.kind = EXPLORE_KIND_EXPLORER;
    told.what = EXPLORE_TOLD_CHANGED;
    told.has_screen = EXPLORE_SCREEN_NO;
    told.name_bytes = 4;
    exploreplan_test_digest(told.app_digest, 1, 0);
    memcpy(buf, &told, sizeof told);
    memcpy(buf + sizeof told, "shop", 4);
    exploreplan_test_raw_args raw = {.payload = buf, .len = sizeof buf, .slot = EXPLOREPLAN_BIND_VERSION_TOLD};
    CHECK_EQ_U64(test, exploreplan_test_step_us(&rank_run, &raw, INT64_MIN), EVTEST_OK);
    CHECK(test, exploreplan_test_book(&rank_run)->wake_s != 0);
    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s + EXPLOREPLAN_DAY_S - 1), EVTEST_OK);
    CHECK_EQ_U64(test, rank_of_version(1), EXPLORE_RANK_NEW);
    CHECK_EQ_U64(test, exploreplan_test_book(&rank_run)->wake_s, 1);
    CHECK_EQ_U64(test, exploreplan_test_tick(&rank_run, start_s + EXPLOREPLAN_DAY_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_book(&rank_run)->rows[0].pick.rank, EXPLORE_RANK_REST);
}

static void t_new_screens_end_the_rest_of_the_old_version(ctest_t *test) {
    open_with_screens(1798100000);
    CHECK_EQ_U64(test, tell_shop(EXPLORE_TOLD_LIVE, 1), EVTEST_OK);
    exploreplan_test_rested_args rest = {.version = 1, .target = 1,
                                         .until_us = (rank_run.now_s + 3600) * EXPLOREPLAN_MICROS_PER_S};
    CHECK_EQ_U64(test, exploreplan_test_rested(&rank_run, &rest), EVTEST_OK);
    CHECK(test, fill_four() == 1 && rank_picks[0].paused);
    CHECK_EQ_U64(test, exploreplan_test_screens(&rank_run, 2), EVTEST_OK);
    CHECK(test, fill_four() == 1 && !rank_picks[0].paused);
    CHECK_EQ_U64(test, rank_picks[0].version, 2);
}

CTEST_SUITE("exploreplan_rank",
            {"r11_a_landed_change_comes_first_for_a_day", t_r11_a_landed_change_comes_first_for_a_day},
            {"r11_release_and_live_after_day", t_r11_release_and_live_after_day},
            {"a_version_that_is_gone_is_not_explored", t_a_version_that_is_gone_is_not_explored},
            {"not_live_is_still_explored_and_several_live", t_not_live_is_still_explored_and_several_live},
            {"rested_pauses_until_deadline", t_rested_pauses_until_deadline},
            {"deferred_expiry_emits_told_zero", t_deferred_expiry_emits_told_zero},
            {"nothing_runs_before_a_person_switches_it_on", t_nothing_runs_before_a_person_switches_it_on},
            {"a_held_target_is_paused_until_a_person_lets_it_go", t_a_held_target_is_paused_until_a_person_lets_it_go},
            {"live_ends_the_release_step", t_live_ends_the_release_step},
            {"not_live_inside_the_day_stays_rank_one", t_not_live_inside_the_day_stays_rank_one},
            {"a_word_that_changes_nothing_writes_nothing", t_a_word_that_changes_nothing_writes_nothing},
            {"another_good_version_is_told", t_another_good_version_is_told},
            {"a_change_at_an_unknown_time_ends_too", t_a_change_at_an_unknown_time_ends_too},
            {"new_screens_end_the_rest_of_the_old_version", t_new_screens_end_the_rest_of_the_old_version})
