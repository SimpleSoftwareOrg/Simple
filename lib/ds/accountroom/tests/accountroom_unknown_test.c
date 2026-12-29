#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/accountroom/accountroom.h"
#include "lib/ds/accountroom/tests/accountroom_kit.h"

static void check_unknown(ctest_t *test, accountroom_answer answer) {
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_UNKNOWN);
    CHECK_EQ_U64(test, answer.narrowest, ACCOUNTROOM_NO_WINDOW);
    CHECK_EQ_U64(test, answer.side_by_side, 0);
}

static void check_all_unset(ctest_t *test, accountroom_answer answer) {
    check_unknown(test, answer);
    for (uint32_t place = 0; place < ACCOUNTROOM_WINDOWS; place++) {
        CHECK(test, !answer.known[place]);
        CHECK_EQ_U64(test, answer.agent_ms[place], 0);
    }
}

static void t_an_unknown_share_is_not_room(ctest_t *test) {
    accountroom_kit_empty();
    accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE)->left_known = false;
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
    accountroom_kit_empty();
    accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE)->hour_known[0] = false;
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
    accountroom_kit_empty();
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
    accountroom_kit_account()->window_count = ACCOUNTROOM_WINDOWS + 1;
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
}

static void t_one_unknown_window_makes_all_unknown(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE)->left_known = false;
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_unknown(test, answer);
    CHECK(test, answer.known[0]);
    CHECK(test, !answer.known[1]);
    CHECK_EQ_U64(test, answer.agent_ms[0], 21600000);
    CHECK_EQ_U64(test, answer.agent_ms[1], 0);
    accountroom_kit_account()->window[0].left_ppm = 0;
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_unknown(test, answer);
    CHECK_EQ_U64(test, answer.agent_ms[0], 0);
    CHECK_EQ_U64(test, answer.agent_ms[1], 0);
}

static void t_an_old_share_is_not_room(ctest_t *test) {
    accountroom_window *window;
    accountroom_answer answer;
    accountroom_kit_empty();
    window = accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, 200, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, answer.side_by_side, 10);
    window->sampled_us = accountroom_kit_at(-ACCOUNTROOM_KIT_HOUR);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, answer.side_by_side, 10);
    window->sampled_us = accountroom_kit_at(-ACCOUNTROOM_KIT_HOUR) - 1;
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
}

static void t_a_share_from_the_future_is_unknown(ctest_t *test) {
    accountroom_kit_empty();
    accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE)->sampled_us = accountroom_kit_at(0) + 1;
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
}

static void t_a_reset_that_has_passed_is_unknown(ctest_t *test) {
    accountroom_window *window;
    accountroom_answer answer;
    accountroom_kit_empty();
    window = accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    window->reset_us = accountroom_kit_at(0);
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
    window->reset_us = accountroom_kit_at(0) + 1;
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, answer.side_by_side, 10);
    CHECK_EQ_U64(test, answer.agent_ms[0], 36000000);
}

static void t_a_reset_after_the_window_is_unknown(ctest_t *test) {
    accountroom_window *window;
    accountroom_answer answer;
    accountroom_kit_empty();
    window = accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, answer.side_by_side, 10);
    window->reset_us += 1;
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
}

static void t_a_figure_above_its_limit_is_unknown(ctest_t *test) {
    accountroom_kit_empty();
    (void)accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM + 1, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
    accountroom_kit_empty();
    accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE)->fresh_ppm = ACCOUNTROOM_WHOLE_PPM + 1;
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
    accountroom_kit_empty();
    (void)accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_HOUR_MOST_PPM + 1, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
    accountroom_kit_empty();
    accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE)->length_us = ACCOUNTROOM_LENGTH_MOST_US + 1;
    check_all_unset(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR));
}

static void t_a_figure_at_its_limit_is_taken(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_HOUR_MOST_PPM, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_FULL);
    CHECK_EQ_U64(test, answer.agent_ms[0], 3600);
    accountroom_kit_empty();
    (void)accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, 144000);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, answer.side_by_side, 10);
}

static void t_a_share_of_nothing_counts_as_the_smallest(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 0, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, answer.side_by_side, 1000000);
    CHECK_EQ_U64(test, answer.agent_ms[0], 3600000000000);
    accountroom_kit_empty();
    (void)accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 1, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, answer.side_by_side, 1000000);
    CHECK_EQ_U64(test, answer.agent_ms[0], 3600000000000);
}

static void t_a_run_without_a_length_is_unknown(ctest_t *test) {
    accountroom_question question = accountroom_kit_run(ACCOUNTROOM_KIT_HOUR);
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    question.run_us = 0;
    answer = accountroom_of(accountroom_kit_account(), &question);
    check_unknown(test, answer);
    CHECK(test, answer.known[0]);
    CHECK_EQ_U64(test, answer.agent_ms[0], 21600000);
    question.run_us = ACCOUNTROOM_LENGTH_MOST_US + 1;
    answer = accountroom_of(accountroom_kit_account(), &question);
    check_unknown(test, answer);
    CHECK(test, answer.known[0]);
    CHECK_EQ_U64(test, answer.agent_ms[0], 21600000);
}

static void t_the_longest_run_does_not_overflow(ctest_t *test) {
    accountroom_question question = accountroom_kit_run(ACCOUNTROOM_KIT_HOUR);
    accountroom_answer answer;
    question.run_us = ACCOUNTROOM_LENGTH_MOST_US;
    accountroom_kit_empty();
    (void)accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 1, 144000, 144000);
    answer = accountroom_of(accountroom_kit_account(), &question);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, answer.side_by_side, 416);
    CHECK_EQ_U64(test, answer.agent_ms[0], 3600000000000);
    accountroom_kit_empty();
    (void)accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_HOUR_MOST_PPM, 144000, 144000);
    answer = accountroom_of(accountroom_kit_account(), &question);
    CHECK_EQ_U64(test, answer.verdict, ACCOUNTROOM_FULL);
    CHECK_EQ_U64(test, answer.side_by_side, 0);
    CHECK_EQ_U64(test, answer.agent_ms[0], 3600);
}

static void t_the_smallest_and_largest_times_are_safe(ctest_t *test) {
    accountroom_question question = accountroom_kit_run(ACCOUNTROOM_KIT_HOUR);
    accountroom_window *window;
    accountroom_kit_empty();
    window = accountroom_kit_add(ACCOUNTROOM_WHOLE_PPM, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    window->sampled_us = INT64_MIN;
    window->reset_us = INT64_MAX;
    question.now_us = INT64_MAX - 1;
    check_all_unset(test, accountroom_of(accountroom_kit_account(), &question));
    question.now_us = INT64_MIN;
    check_all_unset(test, accountroom_of(accountroom_kit_account(), &question));
}

CTEST_SUITE("accountroom_unknown",
            {"an_unknown_share_is_not_room", t_an_unknown_share_is_not_room},
            {"one_unknown_window_makes_all_unknown", t_one_unknown_window_makes_all_unknown},
            {"an_old_share_is_not_room", t_an_old_share_is_not_room},
            {"a_share_from_the_future_is_unknown", t_a_share_from_the_future_is_unknown},
            {"a_reset_that_has_passed_is_unknown", t_a_reset_that_has_passed_is_unknown},
            {"a_reset_after_the_window_is_unknown", t_a_reset_after_the_window_is_unknown},
            {"a_figure_above_its_limit_is_unknown", t_a_figure_above_its_limit_is_unknown},
            {"a_figure_at_its_limit_is_taken", t_a_figure_at_its_limit_is_taken},
            {"a_share_of_nothing_counts_as_the_smallest", t_a_share_of_nothing_counts_as_the_smallest},
            {"a_run_without_a_length_is_unknown", t_a_run_without_a_length_is_unknown},
            {"the_longest_run_does_not_overflow", t_the_longest_run_does_not_overflow},
            {"the_smallest_and_largest_times_are_safe", t_the_smallest_and_largest_times_are_safe})
