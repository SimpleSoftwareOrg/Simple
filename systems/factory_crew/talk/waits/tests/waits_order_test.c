#include "ctest/ctest.h"
#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

static void t_it_happened_just_before(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked asked = {.run = 10, .key = 1, .about = 42, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_answer(42, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.run, 10);
    CHECK_EQ_U64(test, over.key, 1);
    CHECK_EQ_U64(test, over.result, seq);
    CHECK_EQ_U64(test, over.why, CREW_WAIT_HAPPENED);
    waits_bench_pass(300);
    CHECK(test, waits_bench_tick(300));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_folds_again());
}

static void t_just_after(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked asked = {.run = 10, .key = 2, .about = 55, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    waits_bench_pass(1);
    CHECK(test, waits_bench_answer(55, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.result, seq);
    CHECK_EQ_U64(test, over.why, CREW_WAIT_HAPPENED);
    CHECK(test, waits_find_slot(waits_bench_book(), 10, 2) == NULL);
    waits_bench_pass(300);
    CHECK(test, waits_bench_tick(300));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_folds_again());
}

static void t_in_the_same_step(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked first = {.run = 11, .key = 1, .about = 70, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked second = {.run = 12, .key = 1, .about = 71, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_answer(70, &seq));
    CHECK(test, waits_bench_ask(&first));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.result, seq);
    CHECK(test, waits_bench_ask(&second));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_answer(71, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.result, seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_message_said_wakes_other_run(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked own_wait = {.run = 1, .key = 1, .about = 0, .what = CREW_WAIT_FOR_MESSAGE};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&own_wait));
    CHECK(test, waits_bench_say(1, 0, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_say(2, 0, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.run, 1);
    CHECK_EQ_U64(test, over.result, seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_given_wakes_target_run(ctest_t *test) {
    uint64_t given_seq = 0;
    crew_wait_asked given_wait = {.run = 3, .key = 1, .about = 0, .what = CREW_WAIT_FOR_MESSAGE};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_give(999, 4));
    CHECK(test, waits_bench_give_seq(999, 3, &given_seq));
    CHECK(test, waits_bench_ask(&given_wait));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.run, 3);
    CHECK_EQ_U64(test, over.result, given_seq);
    given_wait.key = 2;
    CHECK(test, waits_bench_ask(&given_wait));
    CHECK(test, waits_bench_give(999, 3));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_folds_again());
}

static void ask_expect_msg(ctest_t *test, uint64_t run, uint64_t key, uint64_t expected_seq) {
    crew_wait_asked asked = {.run = run, .key = key, .about = 0, .what = CREW_WAIT_FOR_MESSAGE};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.result, expected_seq);
}

static void t_given_keeps_message_order(ctest_t *test) {
    uint64_t old_seq = 0;
    uint64_t new_seq = 0;
    uint64_t notice_seq = 0;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_say(4, 0, &old_seq));
    CHECK(test, waits_bench_give_seq(999, 3, &notice_seq));
    CHECK(test, waits_bench_say(4, 0, &new_seq));
    ask_expect_msg(test, 3, 1, old_seq);
    CHECK(test, waits_bench_give(old_seq, 3));
    ask_expect_msg(test, 3, 2, notice_seq);
    ask_expect_msg(test, 3, 3, new_seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_specific_wait_advances_any_mark(ctest_t *test) {
    uint64_t first_seq = 0;
    uint64_t second_seq = 0;
    crew_wait_asked specific = {.run = 10, .key = 1, .about = 42, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked any_wait = {.run = 10, .key = 2, .about = 0, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_answer(42, &first_seq));
    CHECK(test, waits_bench_ask(&specific));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.result, first_seq);
    CHECK(test, waits_bench_ask(&any_wait));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_answer(43, &second_seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.key, 2);
    CHECK_EQ_U64(test, over.result, second_seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_invalid_said_is_ignored(ctest_t *test) {
    uint64_t bad_seq = 0;
    uint64_t good_seq = 0;
    crew_wait_asked wait_any = {.run = 1, .key = 1, .about = 0, .what = CREW_WAIT_FOR_MESSAGE};
    crew_talk_said invalid = {.from_run = 2, .text_bytes = 1, .kind = CREW_TALK_QUESTION};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&wait_any));
    CHECK(test, waits_bench_say_raw(&invalid, &bad_seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_fold_said(&invalid));
    CHECK_EQ_U64(test, waits_bench_book()->happened_next, 0);
    CHECK(test, waits_bench_say(2, 0, &good_seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.result, good_seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_invalid_said_leaves_pending_matches(ctest_t *test) {
    uint64_t good_seq = 0;
    uint64_t bad_seq = 0;
    crew_talk_said invalid = {.from_run = 99, .text_bytes = 1, .kind = CREW_TALK_QUESTION};
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
        crew_wait_asked first = {.run = run, .key = 1, .about = 888, .what = CREW_WAIT_FOR_ANSWER};
        crew_wait_asked second = {.run = run, .key = 2, .about = 888, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&first));
        CHECK(test, waits_bench_ask(&second));
    }
    CHECK(test, waits_bench_answer(888, &good_seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), WAITS_EMIT_MOST);
    CHECK(test, waits_bench_say_raw(&invalid, &bad_seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_folds_again());
}

static void t_any_about_matches_once_in_order(ctest_t *test) {
    uint64_t first_seq = 0;
    uint64_t second_seq = 0;
    crew_wait_asked first = {.run = 5, .key = 1, .about = 0, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked second = {.run = 5, .key = 2, .about = 0, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over over = {0};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_answer(100, &first_seq));
    CHECK(test, waits_bench_answer(101, &second_seq));
    CHECK(test, waits_bench_ask(&first));
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.result, first_seq);
    CHECK(test, waits_bench_ask(&second));
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.result, second_seq);
    CHECK(test, waits_bench_folds_again());
}

static void t_wrong_kind_and_wrong_about_do_not_wake(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked answer_wait = {.run = 1, .key = 1, .about = 50, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked message_wait = {.run = 1, .key = 2, .about = 60, .what = CREW_WAIT_FOR_MESSAGE};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&answer_wait));
    CHECK(test, waits_bench_ask(&message_wait));
    CHECK(test, waits_bench_say(2, 50, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_answer(60, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_give(60, 9));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_answer(50, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_say(2, 60, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_folds_again());
}

static void t_exact_hold_boundary(ctest_t *test) {
    crew_wait_asked asked = {.run = 20, .key = 1, .about = 1, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_over over = {0};
    int64_t until_us;
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&asked));
    until_us = waits_find_slot(waits_bench_book(), 20, 1)->until_us;
    waits_bench_set_time(until_us - 1);
    CHECK(test, waits_bench_tick(269));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    waits_bench_set_time(until_us);
    CHECK(test, waits_bench_tick(1));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.why, CREW_WAIT_STILL);
    CHECK_EQ_U64(test, over.result, 0);
    CHECK(test, waits_bench_folds_again());
}

CTEST_SUITE("waits_order",
            {"it_happened_just_before", t_it_happened_just_before},
            {"just_after", t_just_after},
            {"in_the_same_step", t_in_the_same_step},
            {"message_said_wakes_other_run", t_message_said_wakes_other_run},
            {"given_wakes_target_run", t_given_wakes_target_run},
            {"given_keeps_message_order", t_given_keeps_message_order},
            {"specific_wait_advances_any_mark", t_specific_wait_advances_any_mark},
            {"invalid_said_is_ignored", t_invalid_said_is_ignored},
            {"invalid_said_leaves_pending_matches", t_invalid_said_leaves_pending_matches},
            {"any_about_matches_once_in_order", t_any_about_matches_once_in_order},
            {"wrong_kind_and_wrong_about_do_not_wake", t_wrong_kind_and_wrong_about_do_not_wake},
            {"exact_hold_boundary", t_exact_hold_boundary})
