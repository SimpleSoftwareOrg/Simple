#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_crew/work/accounts/tests/accounts_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 6, OPS_MOST = 64, PEOPLE = 5, GOALS = 6, VENDORS = 3, TIMES = 4 };

typedef bool (*fuzz_op)(const uint8_t *code);

static const uint8_t fuzz_requests[] = {CREW_ASK_GOAL, CREW_ASK_RESERVE, CREW_ASK_RUNS, CREW_ASK_WORD,
                                        CREW_ASK_CLOSE, CREW_ASK_LEND, CREW_ASK_TAKE_BACK, CREW_ASK_BIND,
                                        CREW_ASK_BIND_NEXT};

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t account_of(uint8_t code) {
    return accounts_bench_book()->rows[code % 8u].number;
}

static int64_t time_of(uint8_t code) {
    if (code % TIMES == 0) return 0;
    return accounts_bench_now() < 0 ? code : accounts_bench_now() + (int64_t)code * BENCH_SECOND_US;
}

static bool is_answered(const crew_asked *asked, uint8_t result) {
    if (result != CREW_DONE) return result != 0 && accounts_bench_outputs() == 1;
    require(accounts_bench_outputs() == 2 && asked->caller == CREW_CALLER_PERSON);
    if (asked->what == CREW_ASK_VENDOR_RULE) return accounts_owns_factory(accounts_bench_book(), asked->person);
    if (asked->what == CREW_ASK_ACCOUNT) return true;
    return accounts_find(accounts_bench_book(), asked->about)->person == asked->person;
}

static bool op_ask(const uint8_t *code) {
    crew_asked asked = {.what = fuzz_requests[code[1] % sizeof fuzz_requests], .caller = CREW_CALLER_PERSON,
                        .person = 1u + code[2] % PEOPLE, .about = account_of(code[3]), .second = code[4] % GOALS,
                        .value = code[4] % GOALS, .until_us = time_of(code[5])};
    if (code[1] >= 240) asked.caller = CREW_CALLER_PROGRAM;
    if (code[3] >= 128 && asked.about != 0) asked.person = accounts_find(accounts_bench_book(), asked.about)->person;
    return is_answered(&asked, accounts_bench_ask(&asked, ""));
}

static bool op_add(const uint8_t *code) {
    crew_asked asked = {.what = CREW_ASK_ACCOUNT, .caller = CREW_CALLER_PERSON, .person = 1u + code[2] % PEOPLE,
                        .about = code[3] % 16u, .value = code[4] % (VENDORS + 1u) | (uint64_t)(code[5] % 4u) << 8u};
    return is_answered(&asked, accounts_bench_ask(&asked, code[1] % 8u == 0 ? "" : "name"));
}

static bool op_rule(const uint8_t *code) {
    bench_rule rule = {(uint8_t)(code[1] % (VENDORS + 1u)), code[2] % 4u, code[3] % 5u};
    return accounts_bench_rule(&rule) != 0;
}

static bool op_goal(const uint8_t *code) {
    return accounts_bench_goal(1u + code[1] % PEOPLE, 1u + code[2] % 32u);
}

static bool op_tick(const uint8_t *code) {
    if (accounts_bench_now() >= 0) accounts_bench_pass(code[1]);
    return accounts_bench_tick();
}

static bool op_start(const uint8_t *code) {
    if (code[1] == 255) accounts_bench_lose_time();
    return accounts_bench_restart();
}

static const fuzz_op ops[] = {op_ask, op_ask, op_ask, op_add, op_rule, op_goal, op_tick, op_start};

static void check_loans(const accounts_book *book) {
    for (uint32_t index = 0; index < ACCOUNTS_LOANS; index++) {
        const accounts_loan *loan = &book->loans[index];
        const accounts_row *row = accounts_find(book, loan->account);
        if (loan->account != 0) require(row != NULL && row->is_closed == 0 && row->person != loan->person);
    }
}

static void check_bindings(const accounts_book *book) {
    for (uint32_t index = 0; index < ACCOUNTS_BINDINGS; index++) {
        const accounts_binding *row = &book->bindings[index];
        const accounts_row *account = accounts_find(book, row->account);
        accounts_wish wish = {.goal = row->goal, .person = row->person, .vendor = row->vendor};
        if (row->account == 0) continue;
        require(accounts_bound(book, &wish) == row);
        require(account == NULL || (account->person == row->person && account->vendor == row->vendor));
        require(row->goal != 0 || (account != NULL && account->is_closed == 0));
    }
}

static void check_rows(const accounts_book *book) {
    for (uint32_t index = 0; index < ACCOUNTS_MOST; index++) {
        const accounts_row *row = &book->rows[index];
        if (row->number == 0) continue;
        require(accounts_find(book, row->number) == row && row->person != 0);
        require(row->goal_milli <= CREW_WHOLE_MILLI && row->reserve_milli <= CREW_WHOLE_MILLI);
        require(row->runs_at_once >= 1 && row->runs_at_once <= CREW_RUNS_MOST && row->word <= CREW_WORD_MORE);
        for (uint64_t person = 1; person <= PEOPLE; person++) {
            bool may_use = accounts_bench_may_use(row->number, person, 1);
            require(!may_use || row->is_closed == 0);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t steps = 0;
    require(accounts_bench_open());
    for (size_t offset = 0; offset + OP_BYTES <= size && steps < OPS_MOST; offset += OP_BYTES) {
        require(ops[data[offset] % (sizeof ops / sizeof ops[0])](data + offset));
        check_loans(accounts_bench_book());
        check_bindings(accounts_bench_book());
        check_rows(accounts_bench_book());
        steps++;
    }
    require(accounts_bench_folds_again());
    return 0;
}
