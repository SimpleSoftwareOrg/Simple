#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

void posting_walk_weekly_check_verdict(ctest_t *test, const char *story, const walk_verdict *verdict) {
    for (uint32_t index = 0; index < verdict->count; index++) {
        (void)fprintf(stderr, "UNEXPECTED %s rule=%u words=%s\n", story,
                      (unsigned)verdict->found[index].rule, verdict->found[index].words);
        posting_kit_true(test, false, __LINE__);
    }
}

void posting_walk_weekly_check_known_table(ctest_t *test) {
    (void)test;
}

void posting_walk_weekly_run_extra_known(ctest_t *test) {
    static const char *const EXTRAS[] = {"nleVaV", "nledaU", "nleVareaV"};
    for (size_t index = 0; index < sizeof EXTRAS / sizeof EXTRAS[0]; index++) {
        const walk_verdict *verdict = walk_judge_strict(test, EXTRAS[index]);
        posting_kit_u64(test, verdict->is_played, 1u, __LINE__);
        posting_walk_weekly_check_verdict(test, EXTRAS[index], verdict);
    }
}
