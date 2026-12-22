#ifndef TOOLS_E2E_APP_TESTS_ICASHSWEEP_H
#define TOOLS_E2E_APP_TESTS_ICASHSWEEP_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/tests/icashfake.h"

enum { ICASHSWEEP_SLICES = 14, ICASHSWEEP_CLOSE = 12, ICASHSWEEP_FAR = 400, ICASHSWEEP_LATE_S = 240 };

typedef struct icashsweep_row {
    icashfake_story story;
    uint32_t least;
    uint32_t most;
    uint32_t reach;
} icashsweep_row;

void icashsweep_run(ctest_t *test, const icashsweep_row *row, uint32_t slice);

#endif
