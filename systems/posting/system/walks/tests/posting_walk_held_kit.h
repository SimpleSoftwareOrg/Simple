#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_HELD_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_HELD_KIT_H

#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

enum { HELD_ACT_TOTAL = 45 };

void posting_walk_held_run_slice(ctest_t *test, const posting_walk_weekly_slice *slice);

#endif
