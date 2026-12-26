#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

static exploreplan_test_run tbl_run;
static exploreplan_test_target_out tbl_out;

static void fill_targets(uint32_t count, uint8_t what, uint8_t src_sys) {
    char name[16];
    for (uint32_t idx = 0; idx < count; idx++) {
        exploreplan_test_format_name(name, idx);
        exploreplan_test_told_args args = {.source = idx + 1, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                           .what = what, .has_screen = EXPLORE_SCREEN_NO,
                                           .source_system = src_sys, .app_mark = (uint8_t)(idx & 255u),
                                           .app_sub = (uint8_t)((idx >> 8) + 1u), .name = name};
        (void)exploreplan_test_told(&tbl_run, &args);
    }
}

static void drop_to_rest(ctest_t *test, uint32_t idx) {
    char name[16];
    exploreplan_test_format_name(name, idx);
    exploreplan_test_told_args stop = {.source = 2001 + idx, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                       .what = EXPLORE_TOLD_NOT_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = (uint8_t)(idx & 255u),
                                       .app_sub = (uint8_t)((idx >> 8) + 1u), .name = name};
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &stop), EVTEST_OK);
}

static void check_full_table_refuses(ctest_t *test, uint8_t what, uint8_t src_sys) {
    explore_refused refused;
    (void)exploreplan_test_open(&tbl_run);
    (void)exploreplan_test_start(&tbl_run, 1, 1798100000);
    fill_targets(EXPLOREPLAN_MAX_ROWS, what, src_sys);
    CHECK_EQ_U64(test, exploreplan_row_count(exploreplan_test_book(&tbl_run)), EXPLOREPLAN_MAX_ROWS);

    exploreplan_test_told_args extra = {.source = 9999, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                        .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_NO,
                                        .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 99,
                                        .app_sub = 99, .name = "extra"};
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &extra), EVTEST_OK);
    CHECK(test, exploreplan_test_last_refused(&tbl_run, NULL, &refused));
    CHECK_EQ_U64(test, refused.what, 11);
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_VERSIONS_FULL);
    CHECK_EQ_U64(test, exploreplan_row_count(exploreplan_test_book(&tbl_run)), EXPLOREPLAN_MAX_ROWS);
    exploreplan_target_ref ref = {.project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                  .name_bytes = 5, .name = (const unsigned char *)"extra"};
    CHECK(test, exploreplan_find_target_by_ref(exploreplan_test_book(&tbl_run), &ref) == NULL);
}

static void t_a_full_table_keeps_what_runs_in_production(ctest_t *test) {
    check_full_table_refuses(test, EXPLORE_TOLD_LIVE, EXPLORE_SOURCE_RELEASE);
}

static void t_full_table_keeps_rank_one(ctest_t *test) {
    check_full_table_refuses(test, EXPLORE_TOLD_CHANGED, EXPLORE_SOURCE_LANDING);
}

static void t_full_table_keeps_rank_two(ctest_t *test) {
    check_full_table_refuses(test, EXPLORE_TOLD_RELEASE, EXPLORE_SOURCE_RELEASE);
}

static void t_full_table_evicts_dullest_rank_four(ctest_t *test) {
    (void)exploreplan_test_open(&tbl_run);
    (void)exploreplan_test_start(&tbl_run, 1, 1798100000);
    fill_targets(EXPLOREPLAN_MAX_ROWS, EXPLORE_TOLD_LIVE, EXPLORE_SOURCE_RELEASE);
    drop_to_rest(test, 0);
    drop_to_rest(test, 1);
    exploreplan_test_tally_args dull = {.version = 2, .target = 2, .pieces = 50, .dull_pieces = 50};
    CHECK_EQ_U64(test, exploreplan_test_tally(&tbl_run, &dull), EVTEST_OK);
    tbl_run.now_s += EXPLOREPLAN_TARGET_GAP_S;
    exploreplan_test_told_args extra = {.source = 3000, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                        .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_NO,
                                        .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 77,
                                        .app_sub = 77, .name = "newbie"};
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &extra), EVTEST_OK);
    CHECK(test, exploreplan_find_row_by_version(exploreplan_test_book(&tbl_run), 1) != NULL);
    CHECK(test, exploreplan_find_row_by_version(exploreplan_test_book(&tbl_run), 2) == NULL);
    CHECK(test, exploreplan_test_last_target(&tbl_run, &tbl_out));
    CHECK_EQ_U64(test, tbl_out.target.target, 1025);
}

static void setup_held_and_case(ctest_t *test) {
    char name_existing[16];
    (void)exploreplan_test_open(&tbl_run);
    (void)exploreplan_test_start(&tbl_run, 1, 1798100000);
    fill_targets(EXPLOREPLAN_MAX_ROWS, EXPLORE_TOLD_LIVE, EXPLORE_SOURCE_RELEASE);
    drop_to_rest(test, 0);
    drop_to_rest(test, 1);
    CHECK_EQ_U64(test, exploreplan_test_switch(&tbl_run, 1, 0, EXPLORE_CALLER_PERSON), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_switch(&tbl_run, 1, 1, EXPLORE_CALLER_PROGRAM), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_case_opened(&tbl_run, 2, 2, 9001), EVTEST_OK);
    exploreplan_test_format_name(name_existing, 2);
    exploreplan_test_told_args extra = {.source = 3001, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                        .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                        .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 88,
                                        .app_sub = 88, .name = name_existing};
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &extra), EVTEST_OK);
    extra.app_mark = 89;
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &extra), EVTEST_OK);
}

static void t_a_held_target_keeps_its_name_in_a_full_table(ctest_t *test) {
    char name_held[16];
    char name_case[16];
    exploreplan_test_format_name(name_held, 0);
    exploreplan_test_format_name(name_case, 1);
    setup_held_and_case(test);
    drop_to_rest(test, 3);
    exploreplan_test_told_args new_tgt = {.source = 3002, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                          .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                          .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 90,
                                          .app_sub = 88, .name = "extra_new"};
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &new_tgt), EVTEST_OK);
    const exploreplan_book *book = exploreplan_test_book(&tbl_run);
    const exploreplan_target *held_tgt = exploreplan_find_target_by_id(book, 1);
    const exploreplan_target *case_tgt = exploreplan_find_target_by_id(book, 2);
    CHECK(test, exploreplan_find_row_by_version(book, 1) == NULL && exploreplan_find_row_by_version(book, 2) == NULL);
    CHECK(test, held_tgt != NULL && held_tgt->person_held == 1);
    CHECK_EQ_MEM(test, held_tgt->name, held_tgt->name_bytes, name_held, strlen(name_held));
    CHECK(test, case_tgt != NULL && case_tgt->open_cases == 1);
    CHECK_EQ_MEM(test, case_tgt->name, case_tgt->name_bytes, name_case, strlen(name_case));
    CHECK(test, exploreplan_find_target_by_id(book, 4) == NULL);
    exploreplan_test_closed_args close_args = {.case_num = 10, .target = 2, .version = 2, .cause = 9001};
    CHECK_EQ_U64(test, exploreplan_test_case_closed(&tbl_run, &close_args), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_find_target_by_id(exploreplan_test_book(&tbl_run), 2)->open_cases, 0);
}

static void t_eviction_during_cooldown_emits_place_needed(ctest_t *test) {
    int64_t start_s = 1798100000;
    (void)exploreplan_test_open(&tbl_run);
    (void)exploreplan_test_start(&tbl_run, 1, start_s);
    fill_targets(EXPLOREPLAN_MAX_ROWS, EXPLORE_TOLD_LIVE, EXPLORE_SOURCE_RELEASE);
    drop_to_rest(test, 0);
    uint32_t before = exploreplan_test_count_slot(&tbl_run, EXPLOREPLAN_BIND_TARGET);
    exploreplan_test_told_args extra = {.source = 3000, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                        .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_NO,
                                        .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 77,
                                        .app_sub = 77, .name = "newbie"};
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &extra), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&tbl_run, EXPLOREPLAN_BIND_TARGET) - before, 1);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&tbl_run)), 1);

    CHECK_EQ_U64(test, exploreplan_test_tick(&tbl_run, start_s + EXPLOREPLAN_TARGET_GAP_S - 1), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&tbl_run, EXPLOREPLAN_BIND_TARGET) - before, 1);
    CHECK_EQ_U64(test, exploreplan_test_tick(&tbl_run, start_s + EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&tbl_run, EXPLOREPLAN_BIND_TARGET) - before, 2);
    CHECK(test, exploreplan_test_last_target(&tbl_run, &tbl_out));
    CHECK_EQ_U64(test, tbl_out.target.target, 1);
    CHECK_EQ_U64(test, tbl_out.target.version, 1);
    CHECK_EQ_U64(test, tbl_out.target.is_on, 0);
    CHECK_EQ_U64(test, tbl_out.target.why, EXPLORE_TARGET_PLACE_NEEDED);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&tbl_run)), 0);
}

static uint32_t count_target_id_emits(const exploreplan_test_run *run, uint32_t target_id) {
    uint32_t hits = 0;
    explore_target msg;
    for (uint32_t idx = 0; idx < run->hist_count; idx++) {
        if (run->hist_recs[idx].slot != EXPLOREPLAN_BIND_TARGET) continue;
        memcpy(&msg, run->hist + run->hist_recs[idx].offset, sizeof msg);
        if (msg.target == target_id) hits++;
    }
    return hits;
}

static void setup_two_stops_same_evicted_target(ctest_t *test, int64_t start_s) {
    (void)exploreplan_test_open(&tbl_run);
    (void)exploreplan_test_start(&tbl_run, 1, start_s);
    fill_targets(EXPLOREPLAN_MAX_ROWS - 2, EXPLORE_TOLD_LIVE, EXPLORE_SOURCE_RELEASE);
    exploreplan_test_told_args args = {.source = 5000, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                       .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 1, .app_sub = 90,
                                       .name = "multi"};
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &args), EVTEST_OK);
    tbl_run.now_s = start_s + EXPLOREPLAN_TARGET_GAP_S;
    args.what = EXPLORE_TOLD_NOT_LIVE;
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &args), EVTEST_OK);
    tbl_run.now_s = start_s + 2 * EXPLOREPLAN_TARGET_GAP_S;
    args.app_mark = 2;
    args.what = EXPLORE_TOLD_LIVE;
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &args), EVTEST_OK);
    tbl_run.now_s = start_s + 3 * EXPLOREPLAN_TARGET_GAP_S;
    args.what = EXPLORE_TOLD_NOT_LIVE;
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &args), EVTEST_OK);
    args = (exploreplan_test_told_args){.source = 6001, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                        .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_NO,
                                        .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = 3, .app_sub = 91,
                                        .name = "extra1"};
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &args), EVTEST_OK);
    tbl_run.now_s = start_s + 3 * EXPLOREPLAN_TARGET_GAP_S + 1;
    args.source = 6002;
    args.app_mark = 4;
    args.name = "extra2";
    CHECK_EQ_U64(test, exploreplan_test_told(&tbl_run, &args), EVTEST_OK);
}

static void t_two_stops_same_evicted_target_cooldown(ctest_t *test) {
    int64_t start_s = 1798100000;
    setup_two_stops_same_evicted_target(test, start_s);
    CHECK(test, exploreplan_find_target_by_id(exploreplan_test_book(&tbl_run), 1023) == NULL);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&tbl_run)), 2);
    uint32_t before = count_target_id_emits(&tbl_run, 1023);
    CHECK_EQ_U64(test, exploreplan_test_tick(&tbl_run, start_s + 4 * EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK_EQ_U64(test, count_target_id_emits(&tbl_run, 1023) - before, 1);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&tbl_run)), 1);
    CHECK_EQ_U64(test, exploreplan_test_book(&tbl_run)->wake_s, EXPLOREPLAN_TARGET_GAP_S);

    CHECK_EQ_U64(test, exploreplan_test_tick(&tbl_run, start_s + 5 * EXPLOREPLAN_TARGET_GAP_S - 1), EVTEST_OK);
    CHECK_EQ_U64(test, count_target_id_emits(&tbl_run, 1023) - before, 1);
    CHECK_EQ_U64(test, exploreplan_test_tick(&tbl_run, start_s + 5 * EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK_EQ_U64(test, count_target_id_emits(&tbl_run, 1023) - before, 2);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&tbl_run)), 0);
}

static evtest_rc tell_filler(uint8_t what, uint32_t idx) {
    char name[16];
    exploreplan_test_format_name(name, idx);
    exploreplan_test_told_args args = {.source = 1, .project = 4, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                       .what = what, .has_screen = EXPLORE_SCREEN_NO,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = (uint8_t)(idx & 255u),
                                       .app_sub = (uint8_t)((idx >> 8) + 1u), .name = name};
    return exploreplan_test_told(&tbl_run, &args);
}

static void t_what_is_gone_gives_its_place(ctest_t *test) {
    (void)exploreplan_test_open(&tbl_run);
    (void)exploreplan_test_start(&tbl_run, 1, 1798100000);
    fill_targets(EXPLOREPLAN_MAX_ROWS, EXPLORE_TOLD_LIVE, EXPLORE_SOURCE_RELEASE);
    drop_to_rest(test, 0);
    exploreplan_test_tally_args dull = {.version = 1, .target = 1, .pieces = 50, .dull_pieces = 50};
    CHECK_EQ_U64(test, exploreplan_test_tally(&tbl_run, &dull), EVTEST_OK);
    CHECK_EQ_U64(test, tell_filler(EXPLORE_TOLD_GONE, 5), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_row_count(exploreplan_test_book(&tbl_run)), EXPLOREPLAN_MAX_ROWS - 1);
    CHECK_EQ_U64(test, tell_filler(EXPLORE_TOLD_LIVE, 2000), EVTEST_OK);
    const exploreplan_book *book = exploreplan_test_book(&tbl_run);
    CHECK_EQ_U64(test, exploreplan_row_count(book), EXPLOREPLAN_MAX_ROWS);
    CHECK(test, exploreplan_find_row_by_version(book, 1) != NULL);
    CHECK(test, exploreplan_find_row_by_version(book, 6) == NULL);
    CHECK_EQ_U64(test, exploreplan_test_tick(&tbl_run, tbl_run.now_s + EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_records(&tbl_run, 6, 0), 1);
    CHECK_EQ_U64(test, exploreplan_stop_count(exploreplan_test_book(&tbl_run)), 0);
}

CTEST_SUITE("exploreplan_table",
            {"a_full_table_keeps_what_runs_in_production", t_a_full_table_keeps_what_runs_in_production},
            {"full_table_keeps_rank_one", t_full_table_keeps_rank_one},
            {"full_table_keeps_rank_two", t_full_table_keeps_rank_two},
            {"full_table_evicts_dullest_rank_four", t_full_table_evicts_dullest_rank_four},
            {"a_held_target_keeps_its_name_in_a_full_table", t_a_held_target_keeps_its_name_in_a_full_table},
            {"eviction_during_cooldown_emits_place_needed", t_eviction_during_cooldown_emits_place_needed},
            {"two_stops_same_evicted_target_cooldown", t_two_stops_same_evicted_target_cooldown},
            {"what_is_gone_gives_its_place", t_what_is_gone_gives_its_place})
