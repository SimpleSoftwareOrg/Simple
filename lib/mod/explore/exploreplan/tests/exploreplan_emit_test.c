#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

static exploreplan_test_run emit_run;

static void t_at_most_one_target_record_in_ten_minutes(ctest_t *test) {
    exploreplan_test_target_out out;
    int64_t start_s = 1798100000;
    (void)exploreplan_test_open(&emit_run);
    (void)exploreplan_test_start(&emit_run, 1, start_s);
    (void)exploreplan_test_screens(&emit_run, 1);

    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&emit_run, &args), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET), 1);

    emit_run.now_s = start_s + 100;
    args.what = EXPLORE_TOLD_LIVE;
    args.source_system = EXPLORE_SOURCE_RELEASE;
    CHECK_EQ_U64(test, exploreplan_test_told(&emit_run, &args), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET), 1);

    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, start_s + EXPLOREPLAN_TARGET_GAP_S - 1), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET), 1);

    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, start_s + EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET), 2);
    CHECK(test, exploreplan_test_last_target(&emit_run, &out));
    CHECK_EQ_U64(test, out.target.live, 1);
}

static void t_at_most_sixty_four_records_per_step(ctest_t *test) {
    char name[16];
    int64_t start_s = 1798100000;
    (void)exploreplan_test_open(&emit_run);
    (void)exploreplan_test_start(&emit_run, 1, start_s);
    (void)exploreplan_test_screens(&emit_run, 1);
    for (uint32_t idx = 0; idx < 80; idx++) {
        exploreplan_test_format_name(name, idx);
        exploreplan_test_told_args args = {.source = idx + 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                           .what = EXPLORE_TOLD_LIVE, .has_screen = EXPLORE_SCREEN_YES,
                                           .source_system = EXPLORE_SOURCE_RELEASE,
                                           .app_mark = (uint8_t)(idx + 1), .name = name};
        CHECK_EQ_U64(test, exploreplan_test_told(&emit_run, &args), EVTEST_OK);
    }
    uint32_t before = exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET);
    emit_run.now_s = start_s + EXPLOREPLAN_TARGET_GAP_S;
    CHECK_EQ_U64(test, exploreplan_test_screens(&emit_run, 2), EVTEST_OK);
    uint32_t after_screens = exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET);
    CHECK_EQ_U64(test, after_screens - before, EXPLOREPLAN_PER_STEP);

    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, start_s + EXPLOREPLAN_TARGET_GAP_S + 1), EVTEST_OK);
    uint32_t after_tick = exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET);
    CHECK_EQ_U64(test, after_tick - after_screens, 16);
}

static void t_unsound_version_told_refused(ctest_t *test) {
    unsigned char buf[sizeof(explore_version_told) + 4];
    explore_version_told bad;
    explore_refused refused;
    (void)exploreplan_test_open(&emit_run);
    (void)exploreplan_test_start(&emit_run, 1, 1798100000);
    memset(&bad, 0, sizeof bad);
    bad.what = EXPLORE_TOLD_CHANGED;
    bad.project = 2;
    bad.kind = EXPLORE_KIND_EXPLORER;
    bad.name_bytes = 4;
    bad.source = 1;
    bad.source_system = EXPLORE_SOURCE_NONE;
    exploreplan_test_digest(bad.app_digest, 1, 0);
    memcpy(buf, &bad, sizeof bad);
    memcpy(buf + sizeof bad, "shop", 4);
    exploreplan_test_raw_args raw = {.payload = buf, .len = sizeof buf, .sec = 1798100000,
                                     .slot = EXPLOREPLAN_BIND_VERSION_TOLD};
    CHECK_EQ_U64(test, exploreplan_test_step_raw(&emit_run, &raw), EVTEST_OK);
    CHECK(test, exploreplan_test_last_refused(&emit_run, NULL, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CONTRADICTS);
}

static void t_unsound_screens_refused(ctest_t *test) {
    explore_version_told bad;
    explore_refused refused;
    (void)exploreplan_test_open(&emit_run);
    (void)exploreplan_test_start(&emit_run, 1, 1798100000);
    memset(&bad, 0, sizeof bad);
    bad.what = EXPLORE_TOLD_SCREENS;
    exploreplan_test_digest(bad.screens_digest, 1, 0);
    bad.source = 1;
    bad.source_system = EXPLORE_SOURCE_NONE;
    exploreplan_test_raw_args raw = {.payload = &bad, .len = sizeof bad, .sec = 1798100000,
                                     .slot = EXPLOREPLAN_BIND_VERSION_TOLD};
    CHECK_EQ_U64(test, exploreplan_test_step_raw(&emit_run, &raw), EVTEST_OK);
    CHECK(test, exploreplan_test_last_refused(&emit_run, NULL, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CONTRADICTS);
}

static void t_wake_need_is_relative_seconds(ctest_t *test) {
    int64_t start_s = 1798100000;
    (void)exploreplan_test_open(&emit_run);
    (void)exploreplan_test_start(&emit_run, 1, start_s);
    (void)exploreplan_test_screens(&emit_run, 1);

    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_EXPLORER,
                                       .what = EXPLORE_TOLD_CHANGED, .has_screen = EXPLORE_SCREEN_YES,
                                       .source_system = EXPLORE_SOURCE_LANDING, .app_mark = 1, .name = "shop"};
    CHECK_EQ_U64(test, exploreplan_test_told(&emit_run, &args), EVTEST_OK);

    emit_run.now_s = start_s + 100;
    args.what = EXPLORE_TOLD_LIVE;
    args.source_system = EXPLORE_SOURCE_RELEASE;
    CHECK_EQ_U64(test, exploreplan_test_told(&emit_run, &args), EVTEST_OK);

    const exploreplan_book *book = exploreplan_test_book(&emit_run);
    clockwake_need cooldown = exploreplan_need(book, (start_s + 100) * EXPLOREPLAN_MICROS_PER_S, true);
    CHECK_EQ_U64(test, cooldown.seconds, 500);
    CHECK_EQ_U64(test, book->wake_s, 500);

    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, start_s + EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    clockwake_need expiry = exploreplan_need(book, (start_s + EXPLOREPLAN_DAY_S - 10) * EXPLOREPLAN_MICROS_PER_S, true);
    CHECK_EQ_U64(test, expiry.seconds, 10);
}

static void send_unknown_told(ctest_t *test, uint8_t what, uint8_t src_sys) {
    unsigned char buf[sizeof(explore_version_told) + 4];
    explore_version_told told;
    memset(&told, 0, sizeof told);
    told.source = 1;
    told.project = 2;
    told.name_bytes = 4;
    told.kind = EXPLORE_KIND_EXPLORER;
    told.what = what;
    told.has_screen = EXPLORE_SCREEN_YES;
    told.source_system = src_sys;
    exploreplan_test_digest(told.app_digest, 1, 0);
    memcpy(buf, &told, sizeof told);
    memcpy(buf + sizeof told, "shop", 4);
    exploreplan_test_raw_args raw = {.payload = buf, .len = sizeof buf, .slot = EXPLOREPLAN_BIND_VERSION_TOLD};
    CHECK_EQ_U64(test, exploreplan_test_step_us(&emit_run, &raw, INT64_MIN), EVTEST_OK);
}

static void t_unknown_time_emit_does_not_silence_target(ctest_t *test) {
    int64_t start_s = 1798100000;
    explore_version_told scr;
    (void)exploreplan_test_open(&emit_run);
    CHECK_EQ_U64(test, evtest_kit_start(&emit_run.kit, 1, INT64_MIN), EVTEST_OK);
    memset(&scr, 0, sizeof scr);
    scr.what = EXPLORE_TOLD_SCREENS;
    exploreplan_test_digest(scr.screens_digest, 1, 0);
    exploreplan_test_raw_args scr_raw = {.payload = &scr, .len = sizeof scr, .slot = EXPLOREPLAN_BIND_VERSION_TOLD};
    CHECK_EQ_U64(test, exploreplan_test_step_us(&emit_run, &scr_raw, INT64_MIN), EVTEST_OK);

    send_unknown_told(test, EXPLORE_TOLD_CHANGED, EXPLORE_SOURCE_LANDING);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET), 1);
    send_unknown_told(test, EXPLORE_TOLD_LIVE, EXPLORE_SOURCE_RELEASE);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET), 1);

    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, start_s + EXPLOREPLAN_DAY_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_count_slot(&emit_run, EXPLOREPLAN_BIND_TARGET), 2);
    const exploreplan_row *row = exploreplan_find_row_by_version(exploreplan_test_book(&emit_run), 1);
    CHECK(test, row != NULL && row->dirty == 0);
}

static evtest_rc tell_kiosk(uint8_t what, uint8_t mark, const char *name) {
    exploreplan_test_told_args args = {.source = 1, .project = 2, .kind = EXPLORE_KIND_RANDOM_INPUT,
                                       .what = what, .has_screen = EXPLORE_SCREEN_NO,
                                       .source_system = EXPLORE_SOURCE_RELEASE, .app_mark = mark, .name = name};
    return exploreplan_test_told(&emit_run, &args);
}

static void near_the_end_of_the_day(ctest_t *test) {
    int64_t end_s = 1798100000 + EXPLOREPLAN_DAY_S;
    (void)exploreplan_test_open(&emit_run);
    (void)exploreplan_test_start(&emit_run, 1, 1798100000);
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_CHANGED, 1, "kiosk"), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, end_s - 3600), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&emit_run.kit.bench), 1);
    emit_run.now_s = end_s - 10;
}

static void t_what_leaves_asks_for_no_wake(ctest_t *test) {
    near_the_end_of_the_day(test);
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_GONE, 1, "kiosk"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&emit_run.kit.bench), 0);
    CHECK_EQ_U64(test, exploreplan_need(exploreplan_test_book(&emit_run), 0, true).seconds, 0);
}

static void t_a_change_told_again_begins_a_new_day(ctest_t *test) {
    near_the_end_of_the_day(test);
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_CHANGED, 1, "kiosk"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&emit_run.kit.bench), 0);
    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, emit_run.now_s + 3600), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_book(&emit_run)->rows[0].pick.rank, EXPLORE_RANK_NEW);
}

static void t_an_evicted_row_asks_for_no_wake(ctest_t *test) {
    char name[16];
    int64_t start_s = 1798100000;
    (void)exploreplan_test_open(&emit_run);
    (void)exploreplan_test_start(&emit_run, 1, start_s);
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS - 1; idx++) {
        exploreplan_test_format_name(name, idx);
        CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_LIVE, 1, name), EVTEST_OK);
    }
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_LIVE, 2, "app_0000"), EVTEST_OK);
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_NOT_LIVE, 2, "app_0000"), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_book(&emit_run)->wake_s, EXPLOREPLAN_TARGET_GAP_S);
    emit_run.now_s = start_s + 400;
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_LIVE, 1, "newcomer"), EVTEST_OK);
    CHECK(test, exploreplan_find_row_by_version(exploreplan_test_book(&emit_run), EXPLOREPLAN_MAX_ROWS) == NULL);
    CHECK_EQ_U64(test, evtest_wake_count(&emit_run.kit.bench), 0);
}

static void t_the_oldest_word_is_told_first(ctest_t *test) {
    int64_t start_s = 1798100000;
    (void)exploreplan_test_open(&emit_run);
    (void)exploreplan_test_start(&emit_run, 1, start_s);
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_LIVE, 1, "kiosk"), EVTEST_OK);
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_GONE, 1, "kiosk"), EVTEST_OK);
    CHECK_EQ_U64(test, tell_kiosk(EXPLORE_TOLD_LIVE, 2, "kiosk"), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, start_s + EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_records(&emit_run, 1, 0), 1);
    CHECK_EQ_U64(test, exploreplan_test_records(&emit_run, 2, 1), 0);
    CHECK_EQ_U64(test, exploreplan_test_tick(&emit_run, start_s + 2 * EXPLOREPLAN_TARGET_GAP_S), EVTEST_OK);
    CHECK_EQ_U64(test, exploreplan_test_records(&emit_run, 2, 1), 1);
}

CTEST_SUITE("exploreplan_emit",
            {"at_most_one_target_record_in_ten_minutes", t_at_most_one_target_record_in_ten_minutes},
            {"at_most_sixty_four_records_per_step", t_at_most_sixty_four_records_per_step},
            {"unsound_version_told_refused", t_unsound_version_told_refused},
            {"unsound_screens_refused", t_unsound_screens_refused},
            {"wake_need_is_relative_seconds", t_wake_need_is_relative_seconds},
            {"unknown_time_emit_does_not_silence_target", t_unknown_time_emit_does_not_silence_target},
            {"what_leaves_asks_for_no_wake", t_what_leaves_asks_for_no_wake},
            {"a_change_told_again_begins_a_new_day", t_a_change_told_again_begins_a_new_day},
            {"an_evicted_row_asks_for_no_wake", t_an_evicted_row_asks_for_no_wake},
            {"the_oldest_word_is_told_first", t_the_oldest_word_is_told_first})
