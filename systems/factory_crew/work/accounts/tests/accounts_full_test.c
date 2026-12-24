#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/accounts/tests/accounts_bench.h"

enum { GOAL = 41 };

static uint64_t fill_accounts(void) {
    uint64_t first = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    for (uint32_t index = 1; index < ACCOUNTS_MOST; index++) {
        if (accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC) == 0) return 0;
    }
    return first;
}

static uint8_t add_answer(uint64_t login) {
    crew_asked asked = {.what = CREW_ASK_ACCOUNT, .person = BENCH_OWNER, .about = login,
                        .value = CREW_ANTHROPIC | (uint64_t)CREW_BY_PLAN << 8u};
    return accounts_bench_ask(&asked, "one more");
}

static void t_the_65th_account_is_refused(ctest_t *test) {
    uint64_t first;
    CHECK(test, accounts_bench_open());
    first = fill_accounts();
    CHECK(test, first != 0);
    CHECK_EQ_U64(test, add_answer(7), CREW_FULL);
    CHECK_EQ_U64(test, accounts_bench_outputs(), 1);
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_GOAL, BENCH_OWNER, first, 500), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_lend(first, BENCH_GUEST, 0, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, first, GOAL), CREW_DONE);
    CHECK(test, accounts_bench_may_use(first, BENCH_GUEST, GOAL));
    CHECK(test, accounts_bench_folds_again());
}

static void t_a_full_list_does_not_hide_the_reason(ctest_t *test) {
    crew_asked asked = {.what = CREW_ASK_ACCOUNT, .person = BENCH_SECOND_OWNER,
                        .value = CREW_ANTHROPIC | (uint64_t)CREW_BY_PLAN << 8u};
    CHECK(test, accounts_bench_open() && fill_accounts() != 0);
    asked.about = accounts_bench_book()->rows[0].login;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "not mine"), CREW_NOT_YOURS);
    asked.person = BENCH_GUEST;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "no rule"), CREW_VENDOR_NOT_KNOWN);
}

static void t_the_oldest_closed_account_makes_room(ctest_t *test) {
    uint64_t first;
    uint64_t second;
    uint64_t third;
    CHECK(test, accounts_bench_open());
    first = fill_accounts();
    second = accounts_bench_book()->rows[1].number;
    third = accounts_bench_book()->rows[2].number;
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, third, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, second, 0), CREW_DONE);
    CHECK_EQ_U64(test, add_answer(7), CREW_DONE);
    CHECK(test, accounts_find(accounts_bench_book(), second) == NULL);
    CHECK(test, accounts_find(accounts_bench_book(), third) != NULL);
    CHECK_EQ_U64(test, add_answer(8), CREW_DONE);
    CHECK(test, accounts_find(accounts_bench_book(), third) == NULL);
    CHECK(test, accounts_find(accounts_bench_book(), first) != NULL);
    CHECK_EQ_U64(test, add_answer(9), CREW_FULL);
}

static void t_the_17th_vendor_is_refused(ctest_t *test) {
    CHECK(test, accounts_bench_open());
    for (uint8_t vendor = 1; vendor <= ACCOUNTS_VENDORS; vendor++) {
        CHECK_EQ_U64(test, accounts_bench_rule(&(bench_rule){vendor, CREW_YES, CREW_CHANGE_NEVER}), CREW_DONE);
    }
    CHECK_EQ_U64(test, accounts_bench_rule(&(bench_rule){17, CREW_YES, CREW_CHANGE_NEVER}), CREW_FULL);
    CHECK_EQ_U64(test, accounts_bench_rule(&(bench_rule){16, CREW_NO, CREW_CHANGE_NEVER}), CREW_DONE);
    CHECK_EQ_U64(test, accounts_rule(accounts_bench_book(), 16)->login_on_server, CREW_NO);
}

static void t_requests_for_others_get_no_answer_here(ctest_t *test) {
    CHECK(test, accounts_bench_open());
    for (uint8_t what = CREW_ASK_RESET_HELD; what <= CREW_ASK_BILL; what++) {
        CHECK_EQ_U64(test, accounts_bench_say(what, BENCH_OWNER, 1, 1), 0);
        CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    }
}

static bool play(uint32_t steps) {
    uint64_t first = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    uint64_t second = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    for (uint32_t index = 0; index < steps; index++) {
        int64_t until_us = accounts_bench_now() + (int64_t)(index % 5 + 1) * BENCH_HOUR_S * BENCH_SECOND_US;
        if (accounts_bench_lend(first, 100 + index, index % 3, until_us) != CREW_DONE) return false;
        if (accounts_bench_bind(BENCH_OWNER, index % 2 == 0 ? first : second, 0) != CREW_DONE) return false;
        if (!accounts_bench_goal(BENCH_OWNER, 1 + index)) return false;
        accounts_bench_pass(BENCH_HOUR_S);
        if (!accounts_bench_tick()) return false;
        if (index % 10 == 9 && !accounts_bench_restart()) return false;
    }
    return accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, first, 0) == CREW_DONE;
}

static void t_the_same_log_gives_the_same_book(ctest_t *test) {
    static accounts_book before;
    CHECK(test, accounts_bench_open());
    CHECK(test, play(60));
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 60, CREW_ANTHROPIC), accounts_bench_book()->rows[1].number);
    CHECK(test, accounts_bench_folds_again());
    CHECK(test, accounts_owns_factory(accounts_bench_book(), BENCH_SECOND_OWNER));
    CHECK(test, !accounts_owns_factory(accounts_bench_book(), BENCH_GUEST));
    CHECK(test, !accounts_owns_factory(accounts_bench_book(), 0));
    before = *accounts_bench_book();
    CHECK(test, accounts_bench_open());
    CHECK(test, play(60));
    CHECK_EQ_MEM(test, &before, sizeof before, accounts_bench_book(), sizeof before);
}

CTEST_SUITE("accounts_full",
            {"the_65th_account_is_refused", t_the_65th_account_is_refused},
            {"a_full_list_does_not_hide_the_reason", t_a_full_list_does_not_hide_the_reason},
            {"the_oldest_closed_account_makes_room", t_the_oldest_closed_account_makes_room},
            {"the_17th_vendor_is_refused", t_the_17th_vendor_is_refused},
            {"requests_for_others_get_no_answer_here", t_requests_for_others_get_no_answer_here},
            {"the_same_log_gives_the_same_book", t_the_same_log_gives_the_same_book})
