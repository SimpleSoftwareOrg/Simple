#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

bool walk_is_clean(ctest_t *test, const char *story) {
    const walk_verdict *seen = walk_judge(test, story);
    for (uint32_t index = 0; index < seen->count; index++) {
        (void)fprintf(stderr, "history %s breaks rule %u: %s\n", story, (unsigned)seen->found[index].rule, seen->found[index].words);
    }
    posting_kit_u64(test, seen->count, 0, __LINE__);
    return seen->is_played != 0;
}

void walk_acts_from(ctest_t *test, const char *start, const char *acts) {
    char story[WALK_STORY];
    uint32_t played = 0;
    posting_kit_true(test, walk_is_clean(test, start), __LINE__);
    for (const char *act = acts; *act != '\0'; act++) {
        (void)snprintf(story, sizeof story, "%s%c", start, *act);
        if (walk_is_clean(test, story)) played += 1u;
    }
    posting_kit_true(test, played >= 5u, __LINE__);
}
