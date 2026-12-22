#ifndef TOOLS_E2E_APP_TESTS_WEBSWEEP_H
#define TOOLS_E2E_APP_TESTS_WEBSWEEP_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/sitefake.h"

enum { WEBSWEEP_PARTS = 4 };

void websweep_run(ctest_t *test, const sitefake_story *story, uint64_t part);

#endif
