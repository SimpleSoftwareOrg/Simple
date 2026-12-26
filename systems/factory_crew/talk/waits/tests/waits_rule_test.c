#include "ctest/ctest.h"
#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

static void ask_three_stills(ctest_t *test, uint64_t run, uint64_t about, uint32_t warm_s) {
    crew_wait_over over = {0};
    for (uint64_t key = 1; key <= 3; key++) {
        crew_wait_asked asked = {.run = run, .key = key, .about = about, .warm_s = warm_s, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
        waits_bench_pass(270);
        CHECK(test, waits_bench_tick(270));
        CHECK(test, waits_bench_over_at(0, &over));
        CHECK_EQ_U64(test, over.why, CREW_WAIT_STILL);
    }
}

static void t_still_then_rest_for_short_warm(ctest_t *test) {
    crew_wait_over over = {0};
    crew_wait_asked fourth = {.run = 1, .key = 4, .about = 5, .warm_s = 0, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    ask_three_stills(test, 1, 5, 0);
    CHECK(test, waits_bench_ask(&fourth));
    waits_bench_pass(270);
    CHECK(test, waits_bench_tick(270));
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.why, CREW_WAIT_REST);
    CHECK(test, waits_find_slot(waits_bench_book(), 1, 4)->state == WAITS_STATE_RESTING);
    CHECK(test, waits_bench_folds_again());
}

static void t_long_warm_never_rests_by_count(ctest_t *test) {
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    for (uint64_t key = 1; key <= 5; key++) {
        crew_wait_asked asked = {.run = 2, .key = key, .about = 6, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
        waits_bench_pass(540);
        CHECK(test, waits_bench_tick(540));
        CHECK(test, waits_bench_over_at(0, &over));
        CHECK_EQ_U64(test, over.why, CREW_WAIT_STILL);
    }
    CHECK(test, waits_bench_folds_again());
}

static void check_never_rests(ctest_t *test, uint64_t run, uint8_t what) {
    crew_wait_over over = {0};
    for (uint64_t key = 1; key <= 6; key++) {
        crew_wait_asked asked = {.run = run, .key = key, .about = 7, .warm_s = 300, .what = what};
        CHECK(test, waits_bench_ask(&asked));
        waits_bench_pass(270);
        CHECK(test, waits_bench_tick(270));
        CHECK(test, waits_bench_over_at(0, &over));
        CHECK_EQ_U64(test, over.why, CREW_WAIT_STILL);
    }
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), run)), 0);
}

static void t_landing_and_limit_never_rest(ctest_t *test) {
    CHECK(test, waits_bench_open());
    check_never_rests(test, 1, CREW_WAIT_FOR_LANDING);
    check_never_rests(test, 2, CREW_WAIT_FOR_LIMIT);
    CHECK(test, waits_bench_folds_again());
}

static void t_message_wait_rests_and_is_woken(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked any = {.run = 1, .key = 5, .about = 0, .what = CREW_WAIT_FOR_MESSAGE};
    CHECK(test, waits_bench_open());
    for (uint64_t key = 1; key <= 4; key++) {
        crew_wait_asked asked = {.run = 1, .key = key, .about = 7, .warm_s = 300, .what = CREW_WAIT_FOR_MESSAGE};
        CHECK(test, waits_bench_ask(&asked));
        waits_bench_pass(270);
        CHECK(test, waits_bench_tick(270));
    }
    CHECK(test, waits_bench_say(2, 7, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK_EQ_U64(test, waits_resume_count(waits_bench_book()), 1);
    CHECK_EQ_U64(test, waits_resume_at(waits_bench_book(), 0)->result, seq);
    CHECK(test, waits_bench_ask(&any));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_folds_again());
}

static void t_unknown_time_anchors_on_tick(ctest_t *test) {
    crew_wait_asked asked = {.run = 3, .key = 1, .about = 9, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
    const waits_slot *slot;
    CHECK(test, waits_bench_open());
    waits_bench_lose_time();
    CHECK(test, waits_bench_ask(&asked));
    slot = waits_find_slot(waits_bench_book(), 3, 1);
    CHECK(test, slot != NULL && slot->has_time == 0);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), INT64_MIN).seconds, CLOCKWAKE_UNKNOWN_S);
    waits_bench_set_time(INT64_C(1700001000000000));
    CHECK(test, waits_bench_tick(10));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    slot = waits_find_slot(waits_bench_book(), 3, 1);
    CHECK(test, slot != NULL && slot->has_time == 1);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 540);
    waits_bench_pass(540);
    CHECK(test, waits_bench_tick(540));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_folds_again());
}

static void t_halted_and_gone_folds_clear_slot(ctest_t *test) {
    crew_wait_asked first = {.run = 4, .key = 1, .about = 11, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked second = {.run = 4, .key = 2, .about = 12, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over halted = {.run = 4, .key = 1, .result = 0, .why = CREW_WAIT_HALTED};
    crew_wait_over gone = {.run = 4, .key = 2, .result = 0, .why = CREW_WAIT_GONE};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_fold_asked(&first));
    CHECK(test, waits_bench_fold_asked(&second));
    CHECK(test, waits_bench_fold_over(&halted));
    CHECK(test, waits_bench_fold_over(&gone));
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), 4)), 0);
    CHECK(test, waits_key_done(waits_find_run(waits_bench_book(), 4), 1));
    CHECK(test, waits_key_done(waits_find_run(waits_bench_book(), 4), 2));
    CHECK(test, waits_bench_folds_again());
}

static void rest_and_wake(ctest_t *test, uint64_t run, uint64_t *seq) {
    for (uint64_t key = 1; key <= 4; key++) {
        crew_wait_asked asked = {.run = run, .key = key, .about = run, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
        waits_bench_pass(270);
        CHECK(test, waits_bench_tick(270));
    }
    CHECK(test, waits_bench_answer(run, seq));
    waits_bench_pass(86400);
}

static void t_newest_sixty_four_resumes_are_kept(ctest_t *test) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RESUMES; run++) rest_and_wake(test, run, &seq);
    CHECK_EQ_U64(test, waits_resume_count(waits_bench_book()), WAITS_RESUMES);
    CHECK_EQ_U64(test, waits_bench_book()->dropped_resumes, 0);
    CHECK_EQ_U64(test, waits_resume_at(waits_bench_book(), 0)->run, 1);
    for (uint64_t run = WAITS_RESUMES + 1; run <= WAITS_RESUMES + 2; run++) rest_and_wake(test, run, &seq);
    CHECK_EQ_U64(test, waits_resume_count(waits_bench_book()), WAITS_RESUMES);
    CHECK_EQ_U64(test, waits_bench_book()->dropped_resumes, 2);
    CHECK_EQ_U64(test, waits_resume_at(waits_bench_book(), 0)->run, 3);
    CHECK_EQ_U64(test, waits_resume_at(waits_bench_book(), WAITS_RESUMES - 1)->run, WAITS_RESUMES + 2);
    CHECK_EQ_U64(test, waits_resume_at(waits_bench_book(), WAITS_RESUMES - 1)->result, seq);
    CHECK(test, waits_resume_at(waits_bench_book(), WAITS_RESUMES) == NULL);
    CHECK(test, waits_bench_folds_again());
}

static void t_clamped_hold_keeps_remaining_time(ctest_t *test) {
    crew_wait_asked asked = {.run = 5, .key = 1, .about = 99, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    waits_bench_set_time(INT64_MAX - 10 * WAITS_BENCH_SECOND_US);
    CHECK(test, waits_bench_ask(&asked));
    CHECK(test, waits_find_slot(waits_bench_book(), 5, 1)->until_us == INT64_MAX);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 10);
    CHECK(test, waits_bench_tick(1));
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 10);
    waits_bench_set_time(INT64_MAX);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 1);
    CHECK(test, waits_bench_tick(10));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 1);
    CHECK(test, waits_bench_folds_again());
}

static void t_clamped_due_wait_not_starved(ctest_t *test) {
    crew_wait_asked holding = {.run = 1, .key = 1, .about = 1, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked due = {.run = 2, .key = 1, .about = 2, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    waits_bench_set_time(INT64_MAX - 400 * WAITS_BENCH_SECOND_US);
    CHECK(test, waits_bench_ask(&holding));
    waits_bench_set_time(INT64_MAX - 270 * WAITS_BENCH_SECOND_US);
    CHECK(test, waits_bench_ask(&due));
    CHECK(test, waits_find_slot(waits_bench_book(), 1, 1)->until_us == INT64_MAX);
    CHECK(test, waits_find_slot(waits_bench_book(), 2, 1)->until_us == INT64_MAX);
    waits_bench_set_time(INT64_MAX);
    CHECK(test, waits_bench_tick(400));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.run, 2);
    CHECK_EQ_U64(test, over.why, CREW_WAIT_STILL);
    CHECK(test, waits_find_slot(waits_bench_book(), 1, 1) != NULL);
    CHECK(test, waits_bench_folds_again());
}

static void t_clamped_due_wait_earlier_asked_first(ctest_t *test) {
    crew_wait_asked later = {.run = 1, .key = 1, .about = 1, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked earlier = {.run = 2, .key = 1, .about = 2, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over first = {0};
    crew_wait_over second = {0};
    CHECK(test, waits_bench_open());
    waits_bench_set_time(INT64_MAX - 270 * WAITS_BENCH_SECOND_US);
    CHECK(test, waits_bench_ask(&later));
    waits_bench_set_time(INT64_MAX - 540 * WAITS_BENCH_SECOND_US);
    CHECK(test, waits_bench_ask(&earlier));
    CHECK(test, waits_find_slot(waits_bench_book(), 1, 1)->until_us == INT64_MAX);
    CHECK(test, waits_find_slot(waits_bench_book(), 2, 1)->until_us == INT64_MAX);
    waits_bench_set_time(INT64_MAX);
    CHECK(test, waits_bench_tick(540));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 2);
    CHECK(test, waits_bench_over_at(0, &first));
    CHECK(test, waits_bench_over_at(1, &second));
    CHECK_EQ_U64(test, first.run, 2);
    CHECK_EQ_U64(test, second.run, 1);
    CHECK(test, waits_bench_folds_again());
}

static void t_untimed_open_wait_keeps_unknown_wake(ctest_t *test) {
    crew_wait_asked untimed = {.run = 1, .key = 1, .about = 1, .warm_s = 60, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked timed = {.run = 2, .key = 1, .about = 2, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
    evtest_wake_record wake = {0};
    CHECK(test, waits_bench_open());
    waits_bench_lose_time();
    CHECK(test, waits_bench_ask(&untimed));
    waits_bench_set_time(INT64_C(1700001000000000));
    CHECK(test, waits_bench_ask(&timed));
    waits_bench_pass(10);
    CHECK(test, waits_bench_restart());
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, CLOCKWAKE_UNKNOWN_S);
    CHECK_EQ_U64(test, waits_bench_wake_count(), 1);
    CHECK(test, waits_bench_wake_at(0, &wake));
    CHECK_EQ_U64(test, wake.after_s, CLOCKWAKE_UNKNOWN_S);
    waits_bench_pass(520);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 10);
    CHECK(test, waits_bench_folds_again());
}

static void still_once(ctest_t *test, uint64_t run, uint64_t key, uint64_t about) {
    crew_wait_asked asked = {.run = run, .key = key, .about = about, .warm_s = 0, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_ask(&asked));
    waits_bench_pass(270);
    CHECK(test, waits_bench_tick(270));
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.why, CREW_WAIT_STILL);
}

static void t_streak_reuses_cleared_slot_and_drops_oldest(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked clear_two = {.run = 1, .key = 3, .about = 2, .warm_s = 0, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked check_one = {.run = 1, .key = 7, .about = 1, .warm_s = 0, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked check_one_gone = {.run = 1, .key = 9, .about = 1, .warm_s = 0, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked check_three = {.run = 1, .key = 10, .about = 3, .warm_s = 0, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    still_once(test, 1, 1, 1);
    still_once(test, 1, 2, 2);
    CHECK(test, waits_bench_ask(&clear_two));
    CHECK(test, waits_bench_answer(2, &seq));
    still_once(test, 1, 4, 3);
    still_once(test, 1, 5, 4);
    still_once(test, 1, 6, 5);
    CHECK(test, waits_bench_ask(&check_one));
    CHECK_EQ_U64(test, waits_find_slot(waits_bench_book(), 1, 7)->stills, 1);
    still_once(test, 1, 8, 6);
    CHECK(test, waits_bench_ask(&check_one_gone));
    CHECK_EQ_U64(test, waits_find_slot(waits_bench_book(), 1, 9)->stills, 0);
    CHECK(test, waits_bench_ask(&check_three));
    CHECK_EQ_U64(test, waits_find_slot(waits_bench_book(), 1, 10)->stills, 1);
    CHECK(test, waits_bench_folds_again());
}

CTEST_SUITE("waits_rule",
            {"still_then_rest_for_short_warm", t_still_then_rest_for_short_warm},
            {"long_warm_never_rests_by_count", t_long_warm_never_rests_by_count},
            {"landing_and_limit_never_rest", t_landing_and_limit_never_rest},
            {"message_wait_rests_and_is_woken", t_message_wait_rests_and_is_woken},
            {"unknown_time_anchors_on_tick", t_unknown_time_anchors_on_tick},
            {"clamped_hold_keeps_remaining_time", t_clamped_hold_keeps_remaining_time},
            {"clamped_due_wait_not_starved", t_clamped_due_wait_not_starved},
            {"clamped_due_wait_earlier_asked_first", t_clamped_due_wait_earlier_asked_first},
            {"untimed_open_wait_keeps_unknown_wake", t_untimed_open_wait_keeps_unknown_wake},
            {"streak_reuses_cleared_slot_and_drops_oldest", t_streak_reuses_cleared_slot_and_drops_oldest},
            {"halted_and_gone_folds_clear_slot", t_halted_and_gone_folds_clear_slot},
            {"newest_sixty_four_resumes_are_kept", t_newest_sixty_four_resumes_are_kept})
