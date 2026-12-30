#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_NOTICES_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_NOTICES_KIT_H

#include "systems/posting/system/tests/posting_approval_kit.h"

enum { NOTICES_TOOL_RULE = 18, NOTICES_TOOL_ALERTS = 19, NOTICES_TICK_S = 600, NOTICES_TICKS = 432, NOTICES_WORDS = 256 };

void notices_kit_owner(ctest_t *test);
void notices_kit_open(ctest_t *test);

#endif
