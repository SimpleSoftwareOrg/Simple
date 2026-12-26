#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/accounts/tests/accounts_bench.h"

enum { GOAL = 41, NEXT_GOAL = 42, THIRD_GOAL = 43, FIRST_MANY = 1000 };

typedef struct two_accounts {
    uint64_t first;
    uint64_t second;
} two_accounts;

static two_accounts open_with_two(uint8_t vendor) {
    two_accounts two = {0};
    if (!accounts_bench_open()) return two;
    two.first = accounts_bench_add(BENCH_OWNER, vendor);
    two.second = accounts_bench_add(BENCH_OWNER, vendor);
    return two;
}

static uint8_t set_change(uint8_t vendor, uint8_t change) {
    return accounts_bench_rule(&(bench_rule){vendor, CREW_YES, change});
}

static void t_r3_never_means_never(ctest_t *test) {
    two_accounts two = open_with_two(CREW_GOOGLE);
    CHECK(test, two.first != 0 && two.second != 0);
    CHECK_EQ_U64(test, set_change(CREW_GOOGLE, CREW_CHANGE_NEVER), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, GOAL), CREW_VENDOR_FORBIDS);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, 0), CREW_VENDOR_FORBIDS);
    CHECK_EQ_U64(test, accounts_bench_outputs(), 1);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.first, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, GOAL), CREW_VENDOR_FORBIDS);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.first, GOAL), CREW_DONE);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_GOOGLE), two.first);
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, two.first, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_GOOGLE), two.first);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, NEXT_GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_GOOGLE), two.second);
}

static void t_a_person_changes_when_the_vendor_does_not_say_never(ctest_t *test) {
    static const uint8_t changes[] = {CREW_NOT_KNOWN, CREW_CHANGE_BY_PERSON, CREW_CHANGE_BY_ITSELF};
    for (uint32_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        two_accounts two = open_with_two(CREW_GOOGLE);
        CHECK_EQ_U64(test, set_change(CREW_ANTHROPIC, CREW_CHANGE_NEVER), CREW_DONE);
        CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, GOAL), CREW_DONE);
        CHECK_EQ_U64(test, set_change(CREW_GOOGLE, changes[index]), CREW_DONE);
        CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.first, GOAL), CREW_DONE);
        CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, NEXT_GOAL), CREW_DONE);
        CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_GOOGLE), two.first);
        CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, NEXT_GOAL, CREW_GOOGLE), two.second);
    }
}

static void t_a_binding_holds_for_one_person_and_one_vendor(ctest_t *test) {
    two_accounts two = open_with_two(CREW_GOOGLE);
    uint64_t other = accounts_bench_add(BENCH_SECOND_OWNER, CREW_GOOGLE);
    uint64_t another = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_SECOND_OWNER, other, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, another, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_GOOGLE), two.second);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_SECOND_OWNER, GOAL, CREW_GOOGLE), other);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_ANTHROPIC), another);
}

static void t_my_next_goal_is_bound_once(ctest_t *test) {
    two_accounts two = open_with_two(CREW_ANTHROPIC);
    crew_account_bound bound = {0};
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 0, CREW_ANTHROPIC), two.second);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK(test, accounts_bench_goal(BENCH_SECOND_OWNER, THIRD_GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, NEXT_GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 1);
    CHECK(test, accounts_bench_output(CREW_KIND_ACCOUNT_BOUND, 0, &bound, sizeof bound));
    CHECK_EQ_U64(test, bound.goal, NEXT_GOAL);
    CHECK_EQ_U64(test, bound.account, two.second);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, NEXT_GOAL, CREW_ANTHROPIC), two.second);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 0, CREW_ANTHROPIC), 0);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, NEXT_GOAL + 100));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_ANTHROPIC), 0);
}

static void t_a_talk_and_the_factorys_own_work_are_no_next_goal(ctest_t *test) {
    crew_seat_asked seat = {.step = {1, 1, 1}, .item = GOAL, .goal = GOAL, .person = BENCH_OWNER, .job = CREW_JOB_ANSWERER,
                            .work_class = CREW_HARD, .level = CREW_NOW, .worst_origin = CREW_FROM_OWNER};
    two_accounts two = open_with_two(CREW_ANTHROPIC);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, 0), CREW_DONE);
    CHECK(test, accounts_bench_seat(&seat));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    seat.job = CREW_JOB_CODER;
    seat.own_work = 1;
    seat.goal = NEXT_GOAL;
    CHECK(test, accounts_bench_seat(&seat));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 0, CREW_ANTHROPIC), two.second);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_ANTHROPIC), two.second);
}

static void t_the_next_goal_waits_for_its_turn(ctest_t *test) {
    two_accounts two = open_with_two(CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.first, GOAL), CREW_DONE);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK_EQ_U64(test, set_change(CREW_GOOGLE, CREW_CHANGE_NEVER), CREW_DONE);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, NEXT_GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK_EQ_U64(test, set_change(CREW_GOOGLE, CREW_CHANGE_BY_PERSON), CREW_DONE);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, THIRD_GOAL));
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, THIRD_GOAL, CREW_GOOGLE), two.second);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, NEXT_GOAL, CREW_GOOGLE), 0);
}

static void t_a_proposal_without_a_yes_binds_nothing(ctest_t *test) {
    two_accounts two = open_with_two(CREW_ANTHROPIC);
    crew_asked asked = {.what = CREW_ASK_BIND, .caller = CREW_CALLER_PROGRAM, .person = BENCH_OWNER, .about = two.second,
                        .second = GOAL};
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_WORD, BENCH_OWNER, two.first, CREW_WORD_STOP), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_NOT_AGREED);
    asked.what = CREW_ASK_BIND_NEXT;
    asked.second = 0;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_NOT_AGREED);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_ANTHROPIC), 0);
    asked.what = CREW_ASK_BIND;
    asked.second = GOAL;
    asked.caller = CREW_CALLER_PERSON;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_ANTHROPIC), two.second);
    asked.what = CREW_ASK_BIND_NEXT;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_BAD_VALUE);
    asked.what = CREW_ASK_BIND;
    asked.second = 0;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_BAD_VALUE);
}

static void t_a_full_list_gives_up_only_a_quiet_goal(ctest_t *test) {
    two_accounts two = open_with_two(CREW_ANTHROPIC);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, 0), CREW_DONE);
    for (uint64_t goal = 1; goal < ACCOUNTS_BINDINGS; goal++) {
        CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.first, FIRST_MANY + goal), CREW_DONE);
    }
    accounts_bench_pass(BENCH_DAY_S);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, FIRST_MANY + 1));
    accounts_bench_pass((ACCOUNTS_QUIET_DAYS - 1) * BENCH_DAY_S);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.first, GOAL), CREW_FULL);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, FIRST_MANY + 2), CREW_DONE);
    accounts_bench_pass(1);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.first, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_ANTHROPIC), two.first);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 0, CREW_ANTHROPIC), two.second);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 1, CREW_ANTHROPIC), two.first);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 2, CREW_ANTHROPIC), two.second);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 3, CREW_ANTHROPIC), 0);
}

static uint64_t open_with_full_bindings(void) {
    uint64_t account = open_with_two(CREW_ANTHROPIC).first;
    for (uint64_t goal = 0; goal < ACCOUNTS_BINDINGS; goal++) {
        if (accounts_bench_bind(BENCH_OWNER, account, FIRST_MANY + goal) != CREW_DONE) return 0;
    }
    return account;
}

static void t_the_goal_that_was_quiet_longest_gives_up_first(ctest_t *test) {
    uint64_t account = open_with_full_bindings();
    CHECK(test, account != 0);
    for (uint64_t goal = 0; goal < ACCOUNTS_BINDINGS; goal++) {
        if (goal == 200) continue;
        accounts_bench_pass(1);
        CHECK(test, accounts_bench_goal(BENCH_OWNER, FIRST_MANY + (goal ^ 1u)));
    }
    accounts_bench_pass((ACCOUNTS_QUIET_DAYS + 1) * BENCH_DAY_S);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 201, CREW_ANTHROPIC), 0);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 1, CREW_ANTHROPIC), account);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, NEXT_GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 1, CREW_ANTHROPIC), 0);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY, CREW_ANTHROPIC), account);
}

static void t_a_seat_of_another_person_keeps_no_binding(ctest_t *test) {
    uint64_t account = open_with_full_bindings();
    CHECK(test, account != 0);
    accounts_bench_pass(BENCH_DAY_S);
    CHECK(test, accounts_bench_goal(BENCH_SECOND_OWNER, FIRST_MANY));
    CHECK(test, accounts_bench_goal(BENCH_OWNER, FIRST_MANY + 1));
    accounts_bench_pass((ACCOUNTS_QUIET_DAYS - 1) * BENCH_DAY_S + 1);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY, CREW_ANTHROPIC), 0);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, NEXT_GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 1, CREW_ANTHROPIC), account);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 2, CREW_ANTHROPIC), 0);
}

static void t_a_use_at_an_unknown_time_does_not_count_as_old(ctest_t *test) {
    uint64_t account = open_with_full_bindings();
    int64_t start_us = accounts_bench_now();
    CHECK(test, account != 0);
    accounts_bench_lose_time();
    CHECK(test, accounts_bench_goal(BENCH_OWNER, FIRST_MANY));
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, FIRST_MANY + 1), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, GOAL), CREW_FULL);
    accounts_bench_find_time(start_us);
    accounts_bench_pass(ACCOUNTS_QUIET_DAYS * BENCH_DAY_S + 1);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY, CREW_ANTHROPIC), account);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 1, CREW_ANTHROPIC), account);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, FIRST_MANY + 2, CREW_ANTHROPIC), 0);
}

static void t_a_goal_that_works_is_not_forgotten(ctest_t *test) {
    two_accounts two = open_with_two(CREW_ANTHROPIC);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    for (uint64_t goal = 1; goal < 2 * ACCOUNTS_GOALS - 1; goal++) {
        CHECK(test, accounts_bench_goal(BENCH_SECOND_OWNER, FIRST_MANY + goal));
        if (goal == ACCOUNTS_GOALS - 1) CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    }
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, two.second, 0), CREW_DONE);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
}

CTEST_SUITE("accounts_bind",
            {"r3_never_means_never", t_r3_never_means_never},
            {"a_person_changes_when_the_vendor_does_not_say_never", t_a_person_changes_when_the_vendor_does_not_say_never},
            {"a_binding_holds_for_one_person_and_one_vendor", t_a_binding_holds_for_one_person_and_one_vendor},
            {"my_next_goal_is_bound_once", t_my_next_goal_is_bound_once},
            {"a_talk_and_the_factorys_own_work_are_no_next_goal", t_a_talk_and_the_factorys_own_work_are_no_next_goal},
            {"the_next_goal_waits_for_its_turn", t_the_next_goal_waits_for_its_turn},
            {"a_proposal_without_a_yes_binds_nothing", t_a_proposal_without_a_yes_binds_nothing},
            {"a_full_list_gives_up_only_a_quiet_goal", t_a_full_list_gives_up_only_a_quiet_goal},
            {"the_goal_that_was_quiet_longest_gives_up_first", t_the_goal_that_was_quiet_longest_gives_up_first},
            {"a_seat_of_another_person_keeps_no_binding", t_a_seat_of_another_person_keeps_no_binding},
            {"a_use_at_an_unknown_time_does_not_count_as_old", t_a_use_at_an_unknown_time_does_not_count_as_old},
            {"a_goal_that_works_is_not_forgotten", t_a_goal_that_works_is_not_forgotten})
