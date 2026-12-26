#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

static exploreplan_test_run ver_run;
static exploreplan_test_target_out ver_out;

static void open_ver_run(void) {
    (void)exploreplan_test_open(&ver_run);
    (void)exploreplan_test_start(&ver_run, 1, 1798100000);
    (void)exploreplan_test_screens(&ver_run, 1);
}

static void t_a_later_version_has_a_larger_number(ctest_t *test) {
    open_ver_run();
    exploreplan_test_told_args first = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                        .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                        .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    exploreplan_test_told_args second = {.source = 2, .project = 3, .kind = EXPLORE_KIND_EXPLORER,
                                         .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                         .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 2, .name = "till"};
    exploreplan_test_told_args third = first;
    third.app_mark = 3;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &first), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &second), EVTEST_OK);
    ver_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &third), EVTEST_OK);
    const exploreplan_book *book = exploreplan_test_book(&ver_run);
    uint64_t ver_one = book->rows[0].pick.version;
    uint64_t ver_two = book->rows[1].pick.version;
    uint64_t ver_three = book->rows[2].pick.version;
    CHECK(test, ver_one >= 1 && ver_two > ver_one && ver_three > ver_two);
}

static void fill_kiosk_versions(ctest_t *test, exploreplan_test_told_args *args, uint32_t last) {
    for (uint32_t idx = 1; idx <= last; idx++) {
        args->app_mark = (uint8_t)idx;
        args->what = EXPLORE_TOLD_LIVE;
        CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, args), EVTEST_OK);
        args->what = EXPLORE_TOLD_NOT_LIVE;
        CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, args), EVTEST_OK);
    }
}

static void fill_live_fillers(ctest_t *test, uint32_t count) {
    char name[16];
    for (uint32_t idx = 0; idx < count; idx++) {
        exploreplan_test_format_name(name, idx);
        exploreplan_test_told_args filler = {.source = 1000 + idx, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                             .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                             .source_system = EXPLORE_SOURCE_RELEASE,
                                             .app_mark = (uint8_t)(idx & 255u),
                                             .app_sub = (uint8_t)((idx >> 8) + 1u), .name = name};
        CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &filler), EVTEST_OK);
    }
}

static void t_a_release_that_goes_back_gets_its_old_number(ctest_t *test) {
    open_ver_run();
    exploreplan_test_told_args args = {.source = 1, .project = 9, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "kiosk"};
    fill_kiosk_versions(test, &args, EXPLOREPLAN_HISTORY);
    fill_live_fillers(test, EXPLOREPLAN_MAX_ROWS - EXPLOREPLAN_HISTORY + 2);

    const exploreplan_book *book = exploreplan_test_book(&ver_run);
    CHECK(test, exploreplan_find_row_by_version(book, 1) == NULL);
    CHECK(test, exploreplan_find_row_by_version(book, 2) == NULL);

    args.app_mark = 1;
    args.what = EXPLORE_TOLD_LIVE;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &args), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_find_row_by_version(exploreplan_test_book(&ver_run), 1)->app_first, 1);

    args.app_mark = 2;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &args), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_find_row_by_version(exploreplan_test_book(&ver_run), 2)->app_first, 2);
    CHECK_EQ_U64(test, exploreplan_test_book(&ver_run)->next_version, EXPLOREPLAN_MAX_ROWS + 2);
}

static exploreplan_test_told_args kiosk_word(uint8_t what, uint8_t mark) {
    return (exploreplan_test_told_args){.source = 1, .project = 9, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                        .what = what, .has_screen = EXPLORE_SCREEN_NO,
                                        .source_system = EXPLORE_SOURCE_LANDING, .app_mark = mark, .name = "kiosk"};
}

static uint64_t age_after(ctest_t *test, uint32_t programs, uint8_t what) {
    open_ver_run();
    for (uint32_t idx = 1; idx <= programs; idx++) {
        exploreplan_test_told_args land = kiosk_word(EXPLORE_TOLD_CHANGED, (uint8_t)idx);
        CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &land), EVTEST_OK);
        land.what = EXPLORE_TOLD_GONE;
        CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &land), EVTEST_OK);
    }
    exploreplan_test_told_args back = kiosk_word(what, 1);
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &back), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_row_count(exploreplan_test_book(&ver_run)), 1);
    return exploreplan_test_book(&ver_run)->rows[0].app_first;
}

static void t_the_65th_program_without_a_row_is_forgotten(ctest_t *test) {
    CHECK_EQ_U64(test, age_after(test, EXPLOREPLAN_HISTORY, EXPLORE_TOLD_LIVE), 1);
    CHECK_EQ_U64(test, exploreplan_test_book(&ver_run)->rows[0].pick.version, 1);
    CHECK_EQ_U64(test, age_after(test, EXPLOREPLAN_HISTORY + 1, EXPLORE_TOLD_LIVE), 0);
    CHECK_EQ_U64(test, exploreplan_test_book(&ver_run)->rows[0].pick.version, EXPLOREPLAN_HISTORY + 2);
    CHECK_EQ_U64(test, age_after(test, EXPLOREPLAN_HISTORY + 1, EXPLORE_TOLD_CHANGED), EXPLOREPLAN_HISTORY + 2);
}

static void t_programs_of_unknown_age_keep_their_order(ctest_t *test) {
    CHECK_EQ_U64(test, age_after(test, EXPLOREPLAN_HISTORY + 1, EXPLORE_TOLD_LIVE), 0);
    exploreplan_test_told_args shop = kiosk_word(EXPLORE_TOLD_LIVE, 200);
    shop.has_screen = EXPLORE_SCREEN_YES;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    shop.app_mark = 201;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_screens(&ver_run, 2), EVTEST_OK);
    const exploreplan_book *book = exploreplan_test_book(&ver_run);
    const exploreplan_row *first = exploreplan_find_row_by_version(book, book->next_version - 1);
    const exploreplan_row *second = exploreplan_find_row_by_version(book, book->next_version);
    CHECK(test, first != NULL && first->app_first == 0 && first->app_digest[0] == 200);
    CHECK(test, second != NULL && second->app_first == 0 && second->app_digest[0] == 201);
}

static void t_a_program_that_lives_long_keeps_its_age(ctest_t *test) {
    open_ver_run();
    exploreplan_test_told_args shop = kiosk_word(EXPLORE_TOLD_LIVE, 1);
    shop.has_screen = EXPLORE_SCREEN_YES;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    for (uint32_t idx = 0; idx < EXPLOREPLAN_HISTORY + 1; idx++) {
        exploreplan_test_told_args land = kiosk_word(EXPLORE_TOLD_CHANGED, (uint8_t)(100 + idx));
        CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &land), EVTEST_OK);
        land.what = EXPLORE_TOLD_GONE;
        CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &land), EVTEST_OK);
    }
    shop.what = EXPLORE_TOLD_GONE;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_screens(&ver_run, 2), EVTEST_OK);
    shop.what = EXPLORE_TOLD_LIVE;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    const exploreplan_book *book = exploreplan_test_book(&ver_run);
    CHECK_EQ_U64(test, exploreplan_row_count(book), 1);
    CHECK_EQ_U64(test, book->rows[0].app_first, 1);
    CHECK_EQ_U64(test, book->rows[0].pick.version, EXPLOREPLAN_HISTORY + 3);
}

static void t_a_program_that_comes_back_in_time_is_never_told_off(ctest_t *test) {
    open_ver_run();
    exploreplan_test_told_args shop = kiosk_word(EXPLORE_TOLD_LIVE, 1);
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    shop.what = EXPLORE_TOLD_GONE;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&ver_run)), 1);
    shop.what = EXPLORE_TOLD_RELEASE;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&ver_run)), 0);
    CHECK_EQ_U64(test, exploreplan_test_tick(&ver_run, ver_run.now_s + EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_records(&ver_run, 1, 1), 2);
    CHECK_EQ_U64(test, exploreplan_test_records(&ver_run, 1, 0), 0);
}

static void t_the_longest_name_is_kept_whole(ctest_t *test) {
    char name[EXPLORE_NAME_MOST + 1];
    open_ver_run();
    memset(name, 'n', EXPLORE_NAME_MOST);
    name[EXPLORE_NAME_MOST] = 0;
    exploreplan_test_told_args shop = kiosk_word(EXPLORE_TOLD_LIVE, 1);
    shop.name = name;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &shop), EVTEST_OK);
    CHECK(test, exploreplan_test_last_target(&ver_run, &ver_out));
    CHECK_EQ_MEM(test, ver_out.name, ver_out.name_len, name, EXPLORE_NAME_MOST);
}

static void t_nameno_separates_project_and_kind(ctest_t *test) {
    open_ver_run();
    exploreplan_test_told_args first = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                        .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                        .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .name = "shop"};
    exploreplan_test_told_args second = first;
    second.project = 7;
    exploreplan_test_told_args third = first;
    third.kind = EXPLORE_KIND_RANDOM_INPUT;
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &first), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &second), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_told(&ver_run, &third), EVTEST_OK);
    const exploreplan_book *book = exploreplan_test_book(&ver_run);
    CHECK_EQ_U64(test, exploreplan_target_count(book), 3);
    CHECK(test, book->targets[0].name_no != 0 && book->targets[0].name_no != book->targets[1].name_no);
    CHECK(test, book->targets[0].name_no != book->targets[2].name_no);
}

CTEST_SUITE("exploreplan_versions",
            {"a_later_version_has_a_larger_number", t_a_later_version_has_a_larger_number},
            {"a_release_that_goes_back_gets_its_old_number", t_a_release_that_goes_back_gets_its_old_number},
            {"the_65th_program_without_a_row_is_forgotten", t_the_65th_program_without_a_row_is_forgotten},
            {"programs_of_unknown_age_keep_their_order", t_programs_of_unknown_age_keep_their_order},
            {"a_program_that_lives_long_keeps_its_age", t_a_program_that_lives_long_keeps_its_age},
            {"a_program_that_comes_back_in_time_is_never_told_off", t_a_program_that_comes_back_in_time_is_never_told_off},
            {"the_longest_name_is_kept_whole", t_the_longest_name_is_kept_whole},
            {"nameno_separates_project_and_kind", t_nameno_separates_project_and_kind})
