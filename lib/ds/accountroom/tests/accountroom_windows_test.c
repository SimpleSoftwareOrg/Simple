#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/accountroom/accountroom.h"
#include "lib/ds/accountroom/tests/accountroom_kit.h"

static accountroom_account g_accounts[ACCOUNTROOM_ACCOUNTS + 1];
static accountroom_answer g_answers[ACCOUNTROOM_ACCOUNTS + 1];

typedef struct head_want {
    accountroom_verdict verdict;
    uint32_t narrowest;
    uint64_t side;
} head_want;

static void check_head(ctest_t *test, accountroom_answer answer, head_want want) {
    CHECK_EQ_U64(test, answer.verdict, want.verdict);
    CHECK_EQ_U64(test, answer.narrowest, want.narrowest);
    CHECK_EQ_U64(test, answer.side_by_side, want.side);
}

static void check_window(ctest_t *test, accountroom_answer answer, uint32_t place, uint64_t agent_ms) {
    CHECK(test, answer.known[place]);
    CHECK_EQ_U64(test, answer.agent_ms[place], agent_ms);
}

static void check_not_needed(ctest_t *test, accountroom_question question) {
    accountroom_answer answer = accountroom_of(accountroom_kit_account(), &question);
    check_head(test, answer, (head_want){ACCOUNTROOM_NOT_NEEDED, ACCOUNTROOM_NO_WINDOW, 0});
    for (uint32_t place = 0; place < ACCOUNTROOM_WINDOWS; place++) {
        CHECK(test, !answer.known[place]);
        CHECK_EQ_U64(test, answer.agent_ms[place], 0);
    }
}

static void t_the_narrowest_window_decides(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    (void)accountroom_kit_add(60000, 20000, 5000, ACCOUNTROOM_KIT_WEEK);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 1, 3});
    check_window(test, answer, 0, 21600000);
    check_window(test, answer, 1, 10800000);
    accountroom_kit_empty();
    (void)accountroom_kit_add(60000, 20000, 5000, ACCOUNTROOM_KIT_WEEK);
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 3});
    check_window(test, answer, 0, 10800000);
    check_window(test, answer, 1, 21600000);
    accountroom_kit_empty();
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    (void)accountroom_kit_add(60000, 20000, 5000, ACCOUNTROOM_KIT_WEEK);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 3, 3});
    check_window(test, answer, 0, 21600000);
    check_window(test, answer, 1, 21600000);
    check_window(test, answer, 2, 21600000);
    check_window(test, answer, 3, 10800000);
}

static void t_a_short_window_can_be_the_narrowest(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(150000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    (void)accountroom_kit_add(900000, 20000, 5000, ACCOUNTROOM_KIT_WEEK);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 1});
    check_window(test, answer, 0, 5400000);
    check_window(test, answer, 1, 162000000);
}

static void t_equal_runs_are_told_apart_by_hours(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(590000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    (void)accountroom_kit_add(550000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    (void)accountroom_kit_add(550000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(120);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 1, 2});
    check_window(test, answer, 0, 21240000);
    check_window(test, answer, 1, 19800000);
    check_window(test, answer, 2, 19800000);
}

static void t_a_build_never_waits_for_an_account(ctest_t *test) {
    accountroom_question question = accountroom_kit_run(ACCOUNTROOM_KIT_HOUR);
    question.needs_agent = false;
    accountroom_kit_empty();
    accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE)->left_known = false;
    check_not_needed(test, question);
    accountroom_kit_empty();
    (void)accountroom_kit_add(0, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    check_not_needed(test, question);
    accountroom_kit_empty();
    check_not_needed(test, question);
    question.kind = ACCOUNTROOM_KINDS;
    check_not_needed(test, question);
}

static void t_an_empty_account_is_full(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(0, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_head(test, answer, (head_want){ACCOUNTROOM_FULL, 0, 0});
    check_window(test, answer, 0, 0);
}

static void t_a_reset_during_the_run_gives_the_fresh_share(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(50000, 100000, 30, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(180);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 1});
    check_window(test, answer, 0, 1800000);
    accountroom_kit_empty();
    (void)accountroom_kit_add(50000, 100000, 180, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(180);
    check_head(test, answer, (head_want){ACCOUNTROOM_FULL, 0, 0});
    check_window(test, answer, 0, 1800000);
    accountroom_kit_empty();
    (void)accountroom_kit_add(400000, 400000, 30, ACCOUNTROOM_KIT_FIVE);
    check_head(test, accountroom_kit_ask(30), (head_want){ACCOUNTROOM_ROOM, 0, 2});
    check_head(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR), (head_want){ACCOUNTROOM_ROOM, 0, 2});
    check_head(test, accountroom_kit_ask(180), (head_want){ACCOUNTROOM_ROOM, 0, 1});
    answer = accountroom_kit_ask(181);
    check_head(test, answer, (head_want){ACCOUNTROOM_FULL, 0, 0});
    check_window(test, answer, 0, 3600000);
}

static void t_the_reset_is_counted_from_now(ctest_t *test) {
    accountroom_window *window;
    accountroom_kit_empty();
    window = accountroom_kit_add(50000, 100000, 30, ACCOUNTROOM_KIT_FIVE);
    window->sampled_us = accountroom_kit_at(-50);
    check_head(test, accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR), (head_want){ACCOUNTROOM_ROOM, 0, 1});
}

static void t_a_reset_soon_does_not_fill_an_empty_window(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(0, 100000, 30, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(180);
    check_head(test, answer, (head_want){ACCOUNTROOM_FULL, 0, 0});
    check_window(test, answer, 0, 0);
}

static void t_a_long_run_sees_more_than_one_reset(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(50000, 100000, 30, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(1000);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 1});
    check_window(test, answer, 0, 1800000);
}

static void t_a_fresh_window_holds_the_goal(ctest_t *test) {
    accountroom_window *window;
    accountroom_kit_empty();
    window = accountroom_kit_add(50000, 100000, 30, ACCOUNTROOM_KIT_FIVE);
    window->fresh_ppm = 500000;
    check_head(test, accountroom_kit_ask(180), (head_want){ACCOUNTROOM_ROOM, 0, 1});
    window->fresh_ppm = 249999;
    check_head(test, accountroom_kit_ask(180), (head_want){ACCOUNTROOM_FULL, 0, 0});
}

static void t_the_last_part_must_fit(ctest_t *test) {
    accountroom_answer answer;
    accountroom_kit_empty();
    (void)accountroom_kit_add(100000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 1});
    check_window(test, answer, 0, 3600000);
    accountroom_kit_empty();
    (void)accountroom_kit_add(99999, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_head(test, answer, (head_want){ACCOUNTROOM_FULL, 0, 0});
    check_window(test, answer, 0, 3599964);
    accountroom_kit_empty();
    (void)accountroom_kit_add(300000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    answer = accountroom_kit_ask(ACCOUNTROOM_KIT_HOUR);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 3});
    check_window(test, answer, 0, 10800000);
    answer = accountroom_kit_ask(30);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 6});
    check_window(test, answer, 0, 10800000);
}

static void t_a_part_of_a_millisecond_counts_whole(ctest_t *test) {
    accountroom_question question = accountroom_kit_run(ACCOUNTROOM_KIT_HOUR);
    accountroom_kit_empty();
    (void)accountroom_kit_add(100000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    question.run_us = 3600000001;
    check_head(test, accountroom_of(accountroom_kit_account(), &question), (head_want){ACCOUNTROOM_FULL, 0, 0});
    accountroom_kit_empty();
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    question.run_us = 1;
    check_head(test, accountroom_of(accountroom_kit_account(), &question), (head_want){ACCOUNTROOM_ROOM, 0, 21600000});
}

static void t_the_kind_chooses_the_share(ctest_t *test) {
    accountroom_question question = accountroom_kit_run(ACCOUNTROOM_KIT_HOUR);
    accountroom_window *window;
    accountroom_answer answer;
    accountroom_kit_empty();
    window = accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    window->hour_ppm[7] = 300000;
    window->hour_known[7] = true;
    answer = accountroom_of(accountroom_kit_account(), &question);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 6});
    question.kind = 7;
    answer = accountroom_of(accountroom_kit_account(), &question);
    check_head(test, answer, (head_want){ACCOUNTROOM_ROOM, 0, 2});
    check_window(test, answer, 0, 7200000);
    question.kind = 6;
    answer = accountroom_of(accountroom_kit_account(), &question);
    check_head(test, answer, (head_want){ACCOUNTROOM_UNKNOWN, ACCOUNTROOM_NO_WINDOW, 0});
}

static void t_each_account_has_its_own_answer(ctest_t *test) {
    accountroom_question question = accountroom_kit_run(ACCOUNTROOM_KIT_HOUR);
    memset(g_accounts, 0, sizeof g_accounts);
    memset(g_answers, 0, sizeof g_answers);
    accountroom_kit_empty();
    (void)accountroom_kit_add(600000, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    g_accounts[0] = *accountroom_kit_account();
    accountroom_kit_empty();
    (void)accountroom_kit_add(0, 100000, ACCOUNTROOM_KIT_FIVE, ACCOUNTROOM_KIT_FIVE);
    g_accounts[1] = *accountroom_kit_account();
    accountroom_kit_empty();
    g_accounts[2] = *accountroom_kit_account();
    CHECK(test, accountroom_of_all(g_accounts, 3, &question, g_answers));
    CHECK_EQ_U64(test, g_answers[0].verdict, ACCOUNTROOM_ROOM);
    CHECK_EQ_U64(test, g_answers[1].verdict, ACCOUNTROOM_FULL);
    CHECK_EQ_U64(test, g_answers[2].verdict, ACCOUNTROOM_UNKNOWN);
    CHECK(test, accountroom_of_all(g_accounts, 0, &question, g_answers));
    CHECK(test, accountroom_of_all(g_accounts, ACCOUNTROOM_ACCOUNTS, &question, g_answers));
    CHECK(test, !accountroom_of_all(g_accounts, ACCOUNTROOM_ACCOUNTS + 1, &question, g_answers));
    CHECK_EQ_U64(test, g_answers[0].verdict, ACCOUNTROOM_ROOM);
}

CTEST_SUITE("accountroom_windows",
            {"the_narrowest_window_decides", t_the_narrowest_window_decides},
            {"a_short_window_can_be_the_narrowest", t_a_short_window_can_be_the_narrowest},
            {"equal_runs_are_told_apart_by_hours", t_equal_runs_are_told_apart_by_hours},
            {"a_build_never_waits_for_an_account", t_a_build_never_waits_for_an_account},
            {"an_empty_account_is_full", t_an_empty_account_is_full},
            {"a_reset_during_the_run_gives_the_fresh_share", t_a_reset_during_the_run_gives_the_fresh_share},
            {"the_reset_is_counted_from_now", t_the_reset_is_counted_from_now},
            {"a_reset_soon_does_not_fill_an_empty_window", t_a_reset_soon_does_not_fill_an_empty_window},
            {"a_long_run_sees_more_than_one_reset", t_a_long_run_sees_more_than_one_reset},
            {"a_fresh_window_holds_the_goal", t_a_fresh_window_holds_the_goal},
            {"the_last_part_must_fit", t_the_last_part_must_fit},
            {"a_part_of_a_millisecond_counts_whole", t_a_part_of_a_millisecond_counts_whole},
            {"the_kind_chooses_the_share", t_the_kind_chooses_the_share},
            {"each_account_has_its_own_answer", t_each_account_has_its_own_answer})
