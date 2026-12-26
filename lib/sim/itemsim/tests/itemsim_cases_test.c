#include "ctest/ctest.h"
#include "lib/sim/itemsim/tests/itemsim_kit.h"

#include <stdio.h>

static itemsim_result case_results[ITEMSIM_CASES];

static void t_all_forty_one_cases_pass(ctest_t *test) {
    size_t total = itemsim_case_count();
    uint32_t passed = itemsim_run_all(&itemsim_kit_runner, case_results, ITEMSIM_CASES);
    uint32_t number = 1u;
    printf("case | name | end | questions | runs | facts | refused | replay | result\n");
    for (size_t index = 0; index < total; index++) {
        const itemsim_case *entry = itemsim_case_of(number);
        const itemsim_result *res = &case_results[index];
        number = number + 1u;
        printf("%2u | %-29s | %-14s | %u | %u | %u | %u | %s | %s\n",
               entry->number, entry->name, itemsim_end_name(res->actual_end),
               res->questions, res->runs, res->facts, res->refusals,
               res->replay_ok ? "ok" : "bad", itemsim_error_name(res->error));
    }
    CHECK_EQ_U64(test, total, ITEMSIM_CASES);
    CHECK_EQ_U64(test, passed, total);
    CHECK_EQ_U64(test, itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(27)).error, ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_runner.state.meta[0].seen_count, 3);
}

CTEST_SUITE("itemsim_cases", {"all_forty_one_cases_pass", t_all_forty_one_cases_pass})
