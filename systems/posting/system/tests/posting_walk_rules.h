#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_RULES_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_RULES_H

#include "systems/posting/system/tests/posting_walk_kit.h"

enum { WALK_STORY = 64, WALK_FOUND = 24 };

typedef struct walk_verdict {
    walk_finding found[WALK_FOUND];
    uint32_t count;
    uint32_t is_played;
} walk_verdict;

bool walk_take_first(ctest_t *test);
const walk_verdict *walk_judge(ctest_t *test, const char *story);
bool walk_is_clean(ctest_t *test, const char *story);
void walk_acts_from(ctest_t *test, const char *start, const char *acts);

#endif
