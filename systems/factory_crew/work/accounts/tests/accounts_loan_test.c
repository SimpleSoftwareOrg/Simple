#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/accounts/tests/accounts_bench.h"

enum { GOAL = 41, OTHER_GOAL = 42, HALF_HOUR_S = 1800 };

static uint32_t loans_held(void) {
    uint32_t held = 0;
    for (uint32_t index = 0; index < ACCOUNTS_LOANS; index++) {
        if (accounts_bench_book()->loans[index].account != 0) held++;
    }
    return held;
}

static uint8_t take_back(uint64_t account, uint64_t person, uint64_t goal) {
    crew_asked asked = {.what = CREW_ASK_TAKE_BACK, .person = BENCH_OWNER, .about = account, .second = person, .value = goal};
    return accounts_bench_ask(&asked, "");
}

static void t_a_loan_ends_by_itself_at_its_time(ctest_t *test) {
    crew_account_lent over = {0};
    uint64_t account;
    int64_t until_us;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    until_us = accounts_bench_now() + (int64_t)HALF_HOUR_S * BENCH_SECOND_US;
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, until_us), CREW_DONE);
    accounts_bench_pass(HALF_HOUR_S - 1);
    CHECK(test, accounts_bench_may_use(account, BENCH_GUEST, GOAL));
    CHECK(test, accounts_bench_tick());
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    accounts_bench_pass(1);
    CHECK(test, !accounts_bench_may_use(account, BENCH_GUEST, GOAL));
    CHECK(test, accounts_bench_may_use(account, BENCH_OWNER, GOAL));
    CHECK(test, accounts_bench_tick());
    CHECK_EQ_U64(test, accounts_bench_outputs(), 1);
    CHECK(test, accounts_bench_output(CREW_KIND_ACCOUNT_LENT, 0, &over, sizeof over));
    CHECK_EQ_U64(test, over.state, CREW_LOAN_OVER);
    CHECK_EQ_U64(test, over.account, account);
    CHECK_EQ_U64(test, over.owner, BENCH_OWNER);
    CHECK_EQ_U64(test, over.person, BENCH_GUEST);
    CHECK_EQ_I64(test, over.until_us, until_us);
    CHECK_EQ_U64(test, loans_held(), 0);
    CHECK(test, accounts_bench_tick());
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
}

static void t_a_loan_is_for_its_person_and_its_goal(ctest_t *test) {
    uint64_t account;
    uint64_t second;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    second = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, GOAL, 0), CREW_DONE);
    CHECK(test, accounts_bench_may_use(account, BENCH_GUEST, GOAL));
    CHECK(test, !accounts_bench_may_use(account, BENCH_GUEST, OTHER_GOAL));
    CHECK(test, !accounts_bench_may_use(account, BENCH_STRANGER, GOAL));
    CHECK(test, !accounts_bench_may_use(second, BENCH_GUEST, GOAL));
    CHECK_EQ_U64(test, accounts_bench_lend(second, 0, 0, 0), CREW_DONE);
    CHECK(test, accounts_bench_may_use(second, BENCH_STRANGER, OTHER_GOAL));
    CHECK(test, !accounts_bench_may_use(second, 0, OTHER_GOAL));
    CHECK_EQ_U64(test, take_back(account, BENCH_GUEST, 0), CREW_NOT_FOUND);
    CHECK_EQ_U64(test, take_back(account, 0, GOAL), CREW_NOT_FOUND);
    CHECK_EQ_U64(test, take_back(second, BENCH_GUEST, GOAL), CREW_NOT_FOUND);
    CHECK_EQ_U64(test, take_back(account, BENCH_GUEST, GOAL), CREW_DONE);
    CHECK(test, !accounts_bench_may_use(account, BENCH_GUEST, GOAL));
    CHECK_EQ_U64(test, take_back(account, BENCH_GUEST, GOAL), CREW_NOT_FOUND);
    CHECK_EQ_U64(test, loans_held(), 1);
}

static void t_a_loan_taken_back_names_its_end(ctest_t *test) {
    crew_account_lent back = {0};
    uint64_t account;
    int64_t until_us;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    until_us = accounts_bench_now() + (int64_t)HALF_HOUR_S * BENCH_SECOND_US;
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, GOAL, until_us), CREW_DONE);
    CHECK_EQ_U64(test, take_back(account, BENCH_GUEST, GOAL), CREW_DONE);
    CHECK(test, accounts_bench_output(CREW_KIND_ACCOUNT_LENT, 0, &back, sizeof back));
    CHECK_EQ_U64(test, back.state, CREW_TAKEN_BACK);
    CHECK_EQ_U64(test, back.owner, BENCH_OWNER);
    CHECK_EQ_U64(test, back.person, BENCH_GUEST);
    CHECK_EQ_U64(test, back.goal, GOAL);
    CHECK_EQ_I64(test, back.until_us, until_us);
}

static void t_the_same_loan_again_moves_its_end(ctest_t *test) {
    uint64_t account;
    int64_t soon_us;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    soon_us = accounts_bench_now() + BENCH_SECOND_US;
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_OWNER, 0, 0), CREW_BAD_VALUE);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, accounts_bench_now()), CREW_BAD_VALUE);
    CHECK_EQ_U64(test, loans_held(), 0);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, soon_us), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, soon_us + BENCH_SECOND_US), CREW_DONE);
    CHECK_EQ_U64(test, loans_held(), 1);
    accounts_bench_pass(1);
    CHECK(test, accounts_bench_may_use(account, BENCH_GUEST, 0));
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, 0), CREW_DONE);
    accounts_bench_pass(BENCH_DAY_S);
    CHECK(test, accounts_bench_may_use(account, BENCH_GUEST, 0));
    CHECK(test, accounts_bench_tick());
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
}

static void t_an_unknown_time_ends_no_loan_and_opens_none(ctest_t *test) {
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, accounts_bench_now() + 1), CREW_DONE);
    accounts_bench_lose_time();
    CHECK(test, !accounts_bench_may_use(account, BENCH_GUEST, 0));
    CHECK(test, accounts_bench_tick());
    CHECK_EQ_U64(test, accounts_bench_outputs(), 0);
    CHECK_EQ_U64(test, loans_held(), 1);
}

static bool lend_many(uint64_t account, uint32_t count, int64_t until_us) {
    for (uint32_t index = 0; index < count; index++) {
        if (accounts_bench_lend(account, 100 + (uint64_t)index, 0, until_us) != CREW_DONE) return false;
    }
    return true;
}

static void t_many_loans_end_over_two_ticks(ctest_t *test) {
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    CHECK(test, lend_many(account, ACCOUNTS_ENDS_MOST + 1, accounts_bench_now() + BENCH_SECOND_US));
    accounts_bench_pass(1);
    CHECK(test, accounts_bench_tick());
    CHECK_EQ_U64(test, accounts_bench_count(CREW_KIND_ACCOUNT_LENT), ACCOUNTS_ENDS_MOST);
    CHECK(test, accounts_bench_tick());
    CHECK_EQ_U64(test, accounts_bench_count(CREW_KIND_ACCOUNT_LENT), 1);
    CHECK_EQ_U64(test, loans_held(), 0);
}

static void t_the_257th_loan_is_refused(ctest_t *test) {
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    CHECK(test, lend_many(account, ACCOUNTS_LOANS, 0));
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, 0), CREW_FULL);
    CHECK_EQ_U64(test, accounts_bench_lend(account, 100, 0, 0), CREW_DONE);
    CHECK_EQ_U64(test, take_back(account, 101, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, 0), CREW_DONE);
}

static void t_a_start_asks_for_the_time_again(ctest_t *test) {
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    CHECK_EQ_U64(test, accounts_bench_book()->wake_s, 0);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, accounts_bench_now() + 90000001), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_book()->wake_s, 91);
    accounts_bench_pass(60);
    CHECK(test, accounts_bench_restart());
    CHECK_EQ_U64(test, accounts_bench_book()->wake_s, 31);
}

CTEST_SUITE("accounts_loan",
            {"a_loan_ends_by_itself_at_its_time", t_a_loan_ends_by_itself_at_its_time},
            {"a_loan_is_for_its_person_and_its_goal", t_a_loan_is_for_its_person_and_its_goal},
            {"a_loan_taken_back_names_its_end", t_a_loan_taken_back_names_its_end},
            {"the_same_loan_again_moves_its_end", t_the_same_loan_again_moves_its_end},
            {"an_unknown_time_ends_no_loan_and_opens_none", t_an_unknown_time_ends_no_loan_and_opens_none},
            {"many_loans_end_over_two_ticks", t_many_loans_end_over_two_ticks},
            {"the_257th_loan_is_refused", t_the_257th_loan_is_refused},
            {"a_start_asks_for_the_time_again", t_a_start_asks_for_the_time_again})
