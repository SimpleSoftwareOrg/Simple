#include "ctest/ctest.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

static exploreplan_test_run scr_run;
static exploreplan_test_target_out scr_out;

static void setup_dull_shop_and_fuzz(ctest_t *test) {
    exploreplan_test_told_args shop = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    exploreplan_test_told_args fuzz = {.source = 2, .project = 3, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 2, .name = "fuzz"};
    exploreplan_test_tally_args dull_shop = {.version = 1, .target = 1, .pieces = 20, .dull_pieces = 20};
    exploreplan_test_tally_args dull_fuzz = {.version = 2, .target = 2, .pieces = 20, .dull_pieces = 20};
    (void)exploreplan_test_open(&scr_run);
    (void)exploreplan_test_start(&scr_run, 1, 1798100000);
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 1), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_told(&scr_run, &shop), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_told(&scr_run, &fuzz), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_tally(&scr_run, &dull_shop), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_tally(&scr_run, &dull_fuzz), EVTEST_OK);
}

static void t_a_new_version_of_the_screen_side_makes_every_app_fresh(ctest_t *test) {
    setup_dull_shop_and_fuzz(test);
    CHECK_EQ_U64(test, exploreplan_find_row_by_version(exploreplan_test_book(&scr_run), 1)->pick.dull_pieces, 20);
    scr_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 2), EVTEST_OK);
    const exploreplan_row *renewed = exploreplan_find_row_by_version(exploreplan_test_book(&scr_run), 3);
    const exploreplan_row *kept_fuzz = exploreplan_find_row_by_version(exploreplan_test_book(&scr_run), 2);
    CHECK(test, renewed != NULL);
    CHECK_EQ_U64(test, renewed->pick.dull_pieces, 0);
    CHECK_EQ_U64(test, renewed->pick.rank, EXPLORE_RANK_LIVE);
    CHECK_EQ_U64(test, renewed->app_first, 1);
    CHECK_EQ_U64(test, renewed->screens_first, 3);
    CHECK(test, exploreplan_test_last_target(&scr_run, &scr_out));
    CHECK_EQ_U64(test, scr_out.target.version, 3);
    CHECK_EQ_U64(test, scr_out.target.why, EXPLORE_TARGET_OTHER_SCREENS);
    CHECK(test, kept_fuzz != NULL);
    CHECK_EQ_U64(test, kept_fuzz->pick.dull_pieces, 20);
    uint64_t before = exploreplan_test_book(&scr_run)->next_version;
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 2), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_book(&scr_run)->next_version, before);
}

static void t_screen_target_without_screens_is_refused(ctest_t *test) {
    explore_refused refused;
    (void)exploreplan_test_open(&scr_run);
    (void)exploreplan_test_start(&scr_run, 1, 1798100000);
    exploreplan_test_told_args shop = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&scr_run, &shop), EVTEST_OK);
    CHECK(test, exploreplan_test_last_refused(&scr_run, NULL, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_VERSION_NOT_KNOWN);
    CHECK_EQ_U64(test, exploreplan_row_count(exploreplan_test_book(&scr_run)), 0);
}

static void t_tally_dull_streak_and_refusals(ctest_t *test) {
    explore_refused refused;
    (void)exploreplan_test_open(&scr_run);
    (void)exploreplan_test_start(&scr_run, 1, 1798100000);
    (void)exploreplan_test_screens(&scr_run, 1);
    exploreplan_test_told_args shop = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&scr_run, &shop), EVTEST_OK);

    exploreplan_test_tally_args one = {.version = 1, .target = 1, .pieces = 30, .fresh = 12, .dull_pieces = 1};
    exploreplan_test_tally_args two = {.version = 1, .target = 1, .pieces = 18, .dull_pieces = 18, .node = 2};
    exploreplan_test_tally_args three = {.version = 1, .target = 1, .pieces = 1, .dull_pieces = 1};
    CHECK_EQ_U64(test, exploreplan_test_tally(&scr_run, &one), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_tally(&scr_run, &two), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_find_row_by_version(exploreplan_test_book(&scr_run), 1)->pick.dull_pieces, 19);
    CHECK_EQ_U64(test, exploreplan_test_tally(&scr_run, &three), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_find_row_by_version(exploreplan_test_book(&scr_run), 1)->pick.dull_pieces, 20);

    exploreplan_test_tally_args bad = {.version = 1, .target = 1, .pieces = 5, .fresh = 0, .dull_pieces = 2};
    CHECK_EQ_U64(test, exploreplan_test_tally(&scr_run, &bad), EVTEST_OK);
    CHECK(test, exploreplan_test_last_refused(&scr_run, NULL, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CONTRADICTS);

    exploreplan_test_tally_args unknown = {.version = 900, .target = 1, .pieces = 1, .dull_pieces = 1};
    CHECK_EQ_U64(test, exploreplan_test_tally(&scr_run, &unknown), EVTEST_OK);
    CHECK(test, exploreplan_test_last_refused(&scr_run, NULL, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_VERSION_NOT_KNOWN);
}

static void t_same_app_with_new_screens_gets_new_row(ctest_t *test) {
    (void)exploreplan_test_open(&scr_run);
    (void)exploreplan_test_start(&scr_run, 1, 1798100000);
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 1), EVTEST_OK);
    exploreplan_test_told_args shop = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&scr_run, &shop), EVTEST_OK);
    scr_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    shop.what = EXPLORE_TOLD_GONE;
    CHECK_EQ_U64(test, exploreplan_test_told(&scr_run, &shop), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 2), EVTEST_OK);
    scr_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    shop.what = EXPLORE_TOLD_LIVE;
    CHECK_EQ_U64(test, exploreplan_test_told(&scr_run, &shop), EVTEST_OK);
    const exploreplan_book *book = exploreplan_test_book(&scr_run);
    const exploreplan_row *old_row = exploreplan_find_row_by_version(book, 1);
    const exploreplan_row *new_row = exploreplan_find_row_by_version(book, 2);
    CHECK(test, old_row == NULL);
    CHECK_EQ_U64(test, exploreplan_test_records(&scr_run, 1, 0), 1);
    CHECK(test, new_row != NULL && new_row->announced == 1 && new_row->screens_digest[0] == 2);
    CHECK_EQ_U64(test, new_row->app_first, 1);
    CHECK_EQ_U64(test, new_row->screens_first, 2);
}

static void t_screens_after_day_keeps_rank_in_sync(ctest_t *test) {
    int64_t start_s = 1798100000;
    (void)exploreplan_test_open(&scr_run);
    (void)exploreplan_test_start(&scr_run, 1, start_s);
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 1), EVTEST_OK);
    exploreplan_test_told_args shop = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&scr_run, &shop), EVTEST_OK);
    scr_run.now_s = start_s + EXPLOREPLAN_DAY_S;
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 2), EVTEST_OK);
    CHECK(test, exploreplan_test_last_target(&scr_run, &scr_out));
    const exploreplan_row *row = exploreplan_find_row_by_version(exploreplan_test_book(&scr_run), 2);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, scr_out.target.rank, EXPLORE_RANK_REST);
    CHECK_EQ_U64(test, row->pick.rank, EXPLORE_RANK_REST);
    CHECK_EQ_U64(test, row->has_changed, 0);
}

static evtest_rc tell_app(uint8_t what, uint8_t mark, uint8_t has_screen, const char *name) {
    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = what, .has_screen = has_screen,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = mark, .name = name};
    return exploreplan_test_told(&scr_run, &args);
}

static void open_scr_run(void) {
    (void)exploreplan_test_open(&scr_run);
    (void)exploreplan_test_start(&scr_run, 1, 1798100000);
    (void)exploreplan_test_screens(&scr_run, 1);
}

static void next_record(ctest_t *test, uint64_t version, uint8_t is_on) {
    CHECK_EQ_U64(test, exploreplan_test_tick(&scr_run, scr_run.now_s + EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK(test, exploreplan_test_last_target(&scr_run, &scr_out));
    CHECK_EQ_U64(test, scr_out.target.version, version);
    CHECK_EQ_U64(test, scr_out.target.is_on, is_on);
    CHECK_EQ_U64(test, scr_out.target.why, EXPLORE_TARGET_OTHER_SCREENS);
    CHECK_EQ_U64(test, exploreplan_test_records(&scr_run, version, is_on), 1);
}

static void t_every_old_version_is_told_off_after_new_screens(ctest_t *test) {
    open_scr_run();
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_YES, "shop"), EVTEST_OK);
    scr_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 2, EXPLORE_SCREEN_YES, "shop"), EVTEST_OK);
    scr_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 2), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_records(&scr_run, 3, 1), 1);
    next_record(test, 4, 1);
    next_record(test, 1, 0);
    CHECK_EQ_U64(test, scr_out.target.live, 0);
    CHECK_EQ_U64(test, scr_out.target.rank, EXPLORE_RANK_REST);
    CHECK_EQ_U64(test, scr_out.target.screens_first, 1);
    next_record(test, 2, 0);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&scr_run)), 0);
    CHECK_EQ_U64(test, exploreplan_test_book(&scr_run)->wake_s, 0);
}

static void t_a_version_nobody_was_told_of_leaves_in_silence(ctest_t *test) {
    open_scr_run();
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_YES, "shop"), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 2), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 3), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&scr_run)), 1);
    next_record(test, 1, 0);
    next_record(test, 3, 1);
    CHECK_EQ_U64(test, exploreplan_test_records(&scr_run, 2, 0) + exploreplan_test_records(&scr_run, 2, 1), 0);
    CHECK_EQ_U64(test, exploreplan_test_book(&scr_run)->wake_s, 0);
}

static void t_a_program_that_gets_a_screen_gets_a_new_number(ctest_t *test) {
    open_scr_run();
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_NO, "shop"), EVTEST_OK);
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_YES, "shop"), EVTEST_OK);
    const exploreplan_book *book = exploreplan_test_book(&scr_run);
    const exploreplan_row *row = exploreplan_find_row_by_version(book, 2);
    CHECK_EQ_U64(test, exploreplan_row_count(book), 1);
    CHECK(test, row != NULL && row->app_first == 1 && row->screens_first == 2 && row->live == 1);
    next_record(test, 2, 1);
    next_record(test, 1, 0);
}

static void t_a_screen_program_never_gets_the_number_without_a_screen(ctest_t *test) {
    open_scr_run();
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_NO, "shop"), EVTEST_OK);
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_GONE, 1, EXPLORE_SCREEN_NO, "shop"), EVTEST_OK);
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_YES, "shop"), EVTEST_OK);
    const exploreplan_row *row = exploreplan_find_row_by_version(exploreplan_test_book(&scr_run), 2);
    CHECK(test, row != NULL && row->app_first == 1 && row->screens_first == 2);
}

static void fill_the_stops(ctest_t *test) {
    char name[16];
    open_scr_run();
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        exploreplan_test_format_name(name, idx);
        CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_YES, name), EVTEST_OK);
    }
    scr_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 2), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&scr_run)), EXPLOREPLAN_MAX_STOPS);
}

static void check_told_full(ctest_t *test, uint64_t next_version) {
    explore_refused refused;
    CHECK(test, exploreplan_test_last_refused(&scr_run, NULL, &refused));
    CHECK_EQ_U64(test, refused.what, 11);
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_VERSIONS_FULL);
    CHECK_EQ_U64(test, exploreplan_test_book(&scr_run)->next_version, next_version);
}

static void t_no_off_record_is_lost_when_the_stops_are_full(ctest_t *test) {
    fill_the_stops(test);
    uint64_t next_version = exploreplan_test_book(&scr_run)->next_version;
    CHECK_EQ_U64(test, exploreplan_test_screens(&scr_run, 3), EVTEST_OK);
    check_told_full(test, next_version);
    CHECK_EQ_U64(test, exploreplan_test_book(&scr_run)->screens_digest[0], 2);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&scr_run, EXPLOREPLAN_BIND_REFUSED), 1);
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_GONE, 1, EXPLORE_SCREEN_YES, "app_0000"), EVTEST_OK);
    check_told_full(test, next_version);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&scr_run, EXPLOREPLAN_BIND_REFUSED), 2);
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_NO, "app_0001"), EVTEST_OK);
    check_told_full(test, next_version);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&scr_run, EXPLOREPLAN_BIND_REFUSED), 3);
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_NOT_LIVE, 1, EXPLORE_SCREEN_YES, "app_0002"), EVTEST_OK);
    CHECK_EQ_U64(test, tell_app(EXPLORE_TOLD_LIVE, 1, EXPLORE_SCREEN_YES, "newcomer"), EVTEST_OK);
    check_told_full(test, next_version);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&scr_run, EXPLOREPLAN_BIND_REFUSED), 4);
    CHECK_EQ_U64(test, exploreplan_row_count(exploreplan_test_book(&scr_run)), EXPLOREPLAN_MAX_ROWS);
}

CTEST_SUITE("exploreplan_screens",
            {"a_new_version_of_the_screen_side_makes_every_app_fresh", t_a_new_version_of_the_screen_side_makes_every_app_fresh},
            {"same_app_with_new_screens_gets_new_row", t_same_app_with_new_screens_gets_new_row},
            {"screen_target_without_screens_is_refused", t_screen_target_without_screens_is_refused},
            {"tally_dull_streak_and_refusals", t_tally_dull_streak_and_refusals},
            {"screens_after_day_keeps_rank_in_sync", t_screens_after_day_keeps_rank_in_sync},
            {"every_old_version_is_told_off_after_new_screens", t_every_old_version_is_told_off_after_new_screens},
            {"a_version_nobody_was_told_of_leaves_in_silence", t_a_version_nobody_was_told_of_leaves_in_silence},
            {"a_program_that_gets_a_screen_gets_a_new_number", t_a_program_that_gets_a_screen_gets_a_new_number},
            {"a_screen_program_never_gets_the_number_without_a_screen", t_a_screen_program_never_gets_the_number_without_a_screen},
            {"no_off_record_is_lost_when_the_stops_are_full", t_no_off_record_is_lost_when_the_stops_are_full})
