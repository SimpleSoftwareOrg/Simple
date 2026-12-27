#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_names/run_names.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

static void t_a_brief_that_failed_before_says_the_same(ctest_t *test) {
    static const char *const words[] = {
        "unknown reason",
        "bad input",
        "already taken",
        "no free place",
        "refused",
        "a step failed",
        "a step was ended",
        "unexpected output",
        "the issue cannot be used: it cannot be read, is too long, or has more comments than a run reads",
        "the issue has no Done-when list",
        "the rules cannot be read",
        "the brief cannot be stored",
        "stopped by order",
        "the issue was written by someone outside the repository, or written or changed by someone not among its people",
        "the number belongs to a pull request, not to an issue"};
    for (uint32_t reason = 0; reason < sizeof words / sizeof words[0]; reason++) {
        CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, reason & UINT8_MAX), words[reason]);
    }
}

static void t_the_scan_of_a_brief_has_words(ctest_t *test) {
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_SECRET),
                 "a key or a login token is in the note or in the issue; it is recorded here now, so replace it");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_UNCHECKED),
                 "the brief could not be checked for keys and login tokens, try again");
    CHECK_EQ_STR(test, run_tools_reason_word(RUN_STAGE_BRIEF, RUN_BRIEF_WHY_UNCHECKED + 1u), "unknown");
}

CTEST_SUITE("run_tools_brief",
            {"a_brief_that_failed_before_says_the_same", t_a_brief_that_failed_before_says_the_same},
            {"the_scan_of_a_brief_has_words", t_the_scan_of_a_brief_has_words})
