#ifndef SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_SWITCH_SOURCE_WAIT_H
#define SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_SWITCH_SOURCE_WAIT_H

#include <stdint.h>

#include "ctest/ctest.h"

enum {
    POSTING_SWITCH_WAIT_DISABLED = 1,
    POSTING_SWITCH_WAIT_QUIET = 2,
    POSTING_SWITCH_WAIT_TOO_LONG = 3,
    POSTING_SWITCH_WAIT_KEY = 4
};

void posting_switch_source_wait_case(ctest_t *test, uint8_t cause, uint8_t story_index);
void posting_switch_source_wait_cause(ctest_t *test, uint8_t cause);

#endif
