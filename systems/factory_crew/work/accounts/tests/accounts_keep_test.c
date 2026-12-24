#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/accounts/tests/accounts_bench.h"

enum { GOAL = 41, FIRST_MANY = 1000, BETWEEN = 3000, NEW_GOAL = 5000 };

static bool open_with_never(void) {
    bench_rule rule = {.vendor = CREW_GOOGLE, .login_on_server = CREW_YES, .account_change = CREW_CHANGE_NEVER};
    return accounts_bench_open() && accounts_bench_rule(&rule) == CREW_DONE;
}

static bool many_goals(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!accounts_bench_goal(BENCH_OWNER, FIRST_MANY + index)) return false;
    }
    return true;
}

static void t_a_goal_that_waits_behind_many_keeps_its_account(ctest_t *test) {
    static const uint32_t counts[] = {ACCOUNTS_GOALS - 1, ACCOUNTS_GOALS, ACCOUNTS_GOALS + 1, 3 * ACCOUNTS_GOALS};
    for (uint32_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        uint64_t second;
        CHECK(test, accounts_bench_open());
        CHECK(test, accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC) != 0);
        second = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
        CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
        CHECK(test, many_goals(counts[index]));
        CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, second, 0), CREW_DONE);
        CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
        CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
        CHECK(test, accounts_bench_goal(BENCH_OWNER, FIRST_MANY));
        CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
        CHECK(test, accounts_bench_goal(BENCH_OWNER, NEW_GOAL));
        CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, NEW_GOAL, CREW_ANTHROPIC), second);
        CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_ANTHROPIC), 0);
    }
}

static void t_a_late_old_goal_pushes_out_no_younger_one(ctest_t *test) {
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    CHECK(test, many_goals(ACCOUNTS_GOALS));
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, 0), CREW_DONE);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK(test, many_goals(ACCOUNTS_GOALS));
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 0, CREW_ANTHROPIC), account);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, GOAL + 1));
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL + 1, CREW_ANTHROPIC), account);
}

static void t_only_the_lowest_goal_is_dropped(ctest_t *test) {
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    CHECK(test, many_goals(ACCOUNTS_GOALS - 1));
    CHECK(test, accounts_bench_goal(BENCH_OWNER, NEW_GOAL));
    CHECK(test, accounts_bench_goal(BENCH_OWNER, NEW_GOAL + 1));
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, 0), CREW_DONE);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, NEW_GOAL));
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK(test, accounts_bench_goal(BENCH_OWNER, BETWEEN));
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, BETWEEN, CREW_ANTHROPIC), account);
}

static void t_never_does_not_look_at_another_person(ctest_t *test) {
    uint64_t mine;
    CHECK(test, open_with_never());
    CHECK(test, accounts_bench_add(BENCH_OWNER, CREW_GOOGLE) != 0);
    mine = accounts_bench_add(BENCH_SECOND_OWNER, CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_SECOND_OWNER, mine, GOAL), CREW_DONE);
}

static void t_never_does_not_look_at_another_vendor(ctest_t *test) {
    uint64_t mine;
    CHECK(test, open_with_never());
    CHECK(test, accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC) != 0);
    mine = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, mine, GOAL), CREW_DONE);
}

static void t_never_holds_after_the_first_account_is_closed(ctest_t *test) {
    uint64_t first;
    uint64_t second;
    uint64_t third;
    CHECK(test, open_with_never());
    first = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    second = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    third = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, first, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, third, GOAL), CREW_VENDOR_FORBIDS);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, second, GOAL), CREW_DONE);
}

static void t_never_means_the_oldest_account_and_not_the_first_place(ctest_t *test) {
    uint64_t closed;
    uint64_t oldest;
    uint64_t newest;
    CHECK(test, open_with_never());
    closed = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    oldest = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    for (uint32_t index = 2; index < ACCOUNTS_MOST; index++) {
        CHECK(test, accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC) != 0);
    }
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, closed, 0), CREW_DONE);
    newest = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_book()->rows[0].number, newest);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, newest, GOAL), CREW_VENDOR_FORBIDS);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, oldest, GOAL), CREW_DONE);
}

static void t_never_holds_for_my_next_goal_asked_before_the_rule(ctest_t *test) {
    bench_rule rule = {.vendor = CREW_GOOGLE, .login_on_server = CREW_YES, .account_change = CREW_CHANGE_NEVER};
    uint64_t first;
    uint64_t second;
    CHECK(test, accounts_bench_open());
    first = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    second = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, second, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_rule(&rule), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, second, 0), CREW_VENDOR_FORBIDS);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, first, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 0, CREW_GOOGLE), first);
}

static void t_never_ends_when_the_bound_account_has_left_the_book(ctest_t *test) {
    uint64_t left;
    uint64_t second;
    CHECK(test, open_with_never());
    left = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    second = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, left, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, left, 0), CREW_DONE);
    for (uint32_t index = 1; index < ACCOUNTS_MOST; index++) {
        CHECK(test, accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC) != 0);
    }
    CHECK(test, accounts_find(accounts_bench_book(), left) == NULL);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, second, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_GOOGLE), second);
}

CTEST_SUITE("accounts_keep",
            {"a_goal_that_waits_behind_many_keeps_its_account", t_a_goal_that_waits_behind_many_keeps_its_account},
            {"a_late_old_goal_pushes_out_no_younger_one", t_a_late_old_goal_pushes_out_no_younger_one},
            {"only_the_lowest_goal_is_dropped", t_only_the_lowest_goal_is_dropped},
            {"never_does_not_look_at_another_person", t_never_does_not_look_at_another_person},
            {"never_does_not_look_at_another_vendor", t_never_does_not_look_at_another_vendor},
            {"never_holds_after_the_first_account_is_closed", t_never_holds_after_the_first_account_is_closed},
            {"never_means_the_oldest_account_and_not_the_first_place",
             t_never_means_the_oldest_account_and_not_the_first_place},
            {"never_holds_for_my_next_goal_asked_before_the_rule",
             t_never_holds_for_my_next_goal_asked_before_the_rule},
            {"never_ends_when_the_bound_account_has_left_the_book",
             t_never_ends_when_the_bound_account_has_left_the_book})
