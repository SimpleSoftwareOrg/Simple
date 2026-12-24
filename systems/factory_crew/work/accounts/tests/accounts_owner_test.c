#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/accounts/tests/accounts_bench.h"

enum { GOAL = 41 };

static const crew_asked requests[] = {
    {.what = CREW_ASK_GOAL, .value = 700},
    {.what = CREW_ASK_RESERVE, .value = 100},
    {.what = CREW_ASK_RUNS, .value = 3},
    {.what = CREW_ASK_WORD, .value = CREW_WORD_STOP},
    {.what = CREW_ASK_LEND, .second = BENCH_STRANGER},
    {.what = CREW_ASK_TAKE_BACK, .second = BENCH_STRANGER},
    {.what = CREW_ASK_BIND, .second = GOAL},
    {.what = CREW_ASK_BIND_NEXT},
    {.what = CREW_ASK_CLOSE},
};

enum { REQUESTS = sizeof requests / sizeof requests[0] };

static uint8_t ask_as(const crew_asked *request, uint64_t person, uint64_t account) {
    crew_asked asked = *request;
    asked.person = person;
    asked.about = account;
    return accounts_bench_ask(&asked, "");
}

static bool changes_nothing(const crew_asked *asked, uint8_t result) {
    static accounts_book before;
    before = *accounts_bench_book();
    if (accounts_bench_ask(asked, "") != result || accounts_bench_outputs() != 1) return false;
    return memcmp(&before, accounts_bench_book(), sizeof before) == 0;
}

static void t_r2_only_the_owner_lends_and_changes(ctest_t *test) {
    static const uint64_t others[] = {BENCH_GUEST, BENCH_OWNER};
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_SECOND_OWNER, CREW_ANTHROPIC);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, 0), CREW_DONE);
    for (uint32_t index = 0; index < REQUESTS; index++) {
        crew_asked asked = requests[index];
        for (uint32_t other = 0; other < sizeof others / sizeof others[0]; other++) {
            asked.person = others[other];
            asked.about = account;
            CHECK(test, changes_nothing(&asked, CREW_NOT_YOURS));
            asked.about = account + 1000;
            CHECK(test, changes_nothing(&asked, CREW_NOT_YOURS));
        }
        CHECK_EQ_U64(test, ask_as(&requests[index], BENCH_SECOND_OWNER, account), CREW_DONE);
    }
}

static void t_a_program_changes_nothing(ctest_t *test) {
    uint64_t account;
    crew_asked added = {.what = CREW_ASK_ACCOUNT, .caller = CREW_CALLER_PROGRAM, .person = BENCH_OWNER, .about = 5,
                        .value = CREW_ANTHROPIC | (uint64_t)CREW_BY_PLAN << 8u};
    crew_asked rule = {.what = CREW_ASK_VENDOR_RULE, .caller = CREW_CALLER_PROGRAM, .person = BENCH_OWNER, .value = 1};
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    for (uint32_t index = 0; index < REQUESTS; index++) {
        crew_asked asked = requests[index];
        asked.person = BENCH_OWNER;
        asked.about = account;
        asked.caller = CREW_CALLER_PROGRAM;
        CHECK(test, changes_nothing(&asked, CREW_NOT_AGREED));
    }
    CHECK(test, changes_nothing(&rule, CREW_NOT_AGREED));
    CHECK_EQ_U64(test, accounts_bench_ask(&added, "main"), CREW_NOT_AGREED);
    CHECK_EQ_U64(test, accounts_bench_outputs(), 1);
}

static void t_a_new_account_works_for_nobody_else(ctest_t *test) {
    const accounts_row *row;
    crew_answered answered = {0};
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    CHECK(test, accounts_bench_output(CREW_KIND_ANSWERED, 0, &answered, sizeof answered));
    CHECK_EQ_U64(test, answered.made, account);
    row = accounts_find(accounts_bench_book(), account);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->person, BENCH_OWNER);
    CHECK_EQ_U64(test, row->vendor, CREW_GOOGLE);
    CHECK_EQ_U64(test, row->goal_milli, 1000);
    CHECK_EQ_U64(test, row->reserve_milli, 50);
    CHECK_EQ_U64(test, row->runs_at_once, 1);
    CHECK_EQ_U64(test, row->own_work, 0);
    CHECK_EQ_U64(test, row->word, CREW_NO_WORD);
    CHECK_EQ_MEM(test, row->name, row->name_bytes, "main", 4);
    CHECK(test, accounts_bench_may_use(account, BENCH_OWNER, GOAL));
    CHECK(test, !accounts_bench_may_use(account, BENCH_SECOND_OWNER, GOAL));
    CHECK(test, !accounts_bench_may_use(account, 0, GOAL));
    CHECK(test, !accounts_bench_may_use(account + 1, BENCH_OWNER, GOAL));
}

static void t_a_closed_account_is_refused_at_once_and_stays(ctest_t *test) {
    const accounts_row *row;
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    CHECK_EQ_U64(test, accounts_bench_lend(account, BENCH_GUEST, 0, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, GOAL), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, account, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, account, 0), CREW_DONE);
    CHECK(test, !accounts_bench_may_use(account, BENCH_OWNER, GOAL));
    CHECK(test, !accounts_bench_may_use(account, BENCH_GUEST, GOAL));
    CHECK_EQ_U64(test, accounts_bench_book()->loans[0].account, 0);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 0, CREW_GOOGLE), 0);
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, GOAL, CREW_GOOGLE), account);
    row = accounts_find(accounts_bench_book(), account);
    CHECK(test, row != NULL && row->is_closed == 1 && row->name_bytes == 4);
    for (uint32_t index = 0; index < REQUESTS; index++) {
        CHECK_EQ_U64(test, ask_as(&requests[index], BENCH_OWNER, account), CREW_NOT_FOUND);
        CHECK_EQ_U64(test, accounts_bench_outputs(), 1);
    }
}

static void t_closing_one_account_leaves_the_others_alone(ctest_t *test) {
    uint64_t closed;
    uint64_t open;
    CHECK(test, accounts_bench_open());
    closed = accounts_bench_add(BENCH_OWNER, CREW_GOOGLE);
    open = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    CHECK_EQ_U64(test, accounts_bench_lend(open, BENCH_GUEST, 0, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_bind(BENCH_OWNER, open, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, closed, 0), CREW_DONE);
    CHECK(test, accounts_bench_may_use(open, BENCH_GUEST, GOAL));
    CHECK_EQ_U64(test, accounts_bench_bound(BENCH_OWNER, 0, CREW_ANTHROPIC), open);
}

static void t_others_wait_for_the_vendor_rule(ctest_t *test) {
    static const uint8_t answers[][2] = {{CREW_NOT_KNOWN, CREW_VENDOR_NOT_KNOWN}, {CREW_NO, CREW_VENDOR_FORBIDS},
                                         {CREW_YES, CREW_DONE}, {CREW_NOT_KNOWN, CREW_VENDOR_NOT_KNOWN}};
    crew_asked asked = {.what = CREW_ASK_ACCOUNT, .person = BENCH_GUEST, .about = 70,
                        .value = CREW_GOOGLE | (uint64_t)CREW_BY_KEY << 8u};
    CHECK(test, accounts_bench_open());
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "mine"), CREW_VENDOR_NOT_KNOWN);
    CHECK_EQ_U64(test, accounts_bench_rule(&(bench_rule){CREW_ANTHROPIC, CREW_YES, CREW_CHANGE_BY_PERSON}), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "mine"), CREW_VENDOR_NOT_KNOWN);
    for (uint32_t index = 0; index < sizeof answers / sizeof answers[0]; index++) {
        bench_rule rule = {CREW_GOOGLE, answers[index][0], CREW_CHANGE_BY_PERSON};
        CHECK_EQ_U64(test, accounts_bench_rule(&rule), CREW_DONE);
        asked.about++;
        CHECK_EQ_U64(test, accounts_bench_ask(&asked, "mine"), answers[index][1]);
        CHECK(test, accounts_bench_add(BENCH_SECOND_OWNER, CREW_GOOGLE) != 0);
    }
}

static void t_a_login_belongs_to_one_person(ctest_t *test) {
    crew_asked asked = {.what = CREW_ASK_ACCOUNT, .person = BENCH_OWNER, .about = 70,
                        .value = CREW_GOOGLE | (uint64_t)CREW_BY_KEY << 8u};
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_next_number();
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "mine"), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "again"), CREW_BAD_VALUE);
    asked.person = BENCH_SECOND_OWNER;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "mine"), CREW_NOT_YOURS);
    CHECK_EQ_U64(test, accounts_bench_say(CREW_ASK_CLOSE, BENCH_OWNER, account, 0), CREW_DONE);
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "mine"), CREW_NOT_YOURS);
    asked.person = BENCH_OWNER;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "again"), CREW_DONE);
    asked.about = 0;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "no login yet"), CREW_DONE);
    asked.person = BENCH_SECOND_OWNER;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, "no login yet"), CREW_DONE);
}

CTEST_SUITE("accounts_owner",
            {"r2_only_the_owner_lends_and_changes", t_r2_only_the_owner_lends_and_changes},
            {"a_program_changes_nothing", t_a_program_changes_nothing},
            {"a_new_account_works_for_nobody_else", t_a_new_account_works_for_nobody_else},
            {"a_closed_account_is_refused_at_once_and_stays", t_a_closed_account_is_refused_at_once_and_stays},
            {"closing_one_account_leaves_the_others_alone", t_closing_one_account_leaves_the_others_alone},
            {"others_wait_for_the_vendor_rule", t_others_wait_for_the_vendor_rule},
            {"a_login_belongs_to_one_person", t_a_login_belongs_to_one_person})
