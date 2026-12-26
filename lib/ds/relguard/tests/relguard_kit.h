#ifndef LIB_DS_RELGUARD_TESTS_RELGUARD_KIT_H
#define LIB_DS_RELGUARD_TESTS_RELGUARD_KIT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relguard/relguard.h"

enum { KIT_START_NS = 1000 };

typedef struct relguard_kit_edge {
    uint64_t value;
    uint64_t limit;
} relguard_kit_edge;

relguard *relguard_kit_guard(void);
relguard *relguard_kit_guard_with(const relguard_rule *rule);
relguard_answer relguard_kit_count(relguard *guard, const char *name, relguard_sum before, relguard_sum now);
relguard_answer relguard_kit_took(relguard *guard, relguard_side side, uint32_t times, uint64_t step_ns);
void relguard_kit_quiet(ctest_t *test, relguard_answer answer);
void relguard_kit_stopped(ctest_t *test, relguard_answer answer, relguard_reason reason, relguard_kit_edge edge);

#endif
