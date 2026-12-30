#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_CHECKS_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_CHECKS_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_judge.h"

static inline void posting_kit_true(ctest_t *test, bool is_right, int line) {
    POSTING_KIT_JUDGE.is_true(test, is_right ? 1 : 0, __BASE_FILE__, line, "it holds");
}

static inline void posting_kit_i64(ctest_t *test, int64_t left, int64_t right, int line) {
    POSTING_KIT_JUDGE.is_i64(test, left, right, __BASE_FILE__, line, "left", "right");
}

static inline void posting_kit_u64(ctest_t *test, uint64_t left, uint64_t right, int line) {
    POSTING_KIT_JUDGE.is_u64(test, left, right, __BASE_FILE__, line, "left", "right");
}

static inline void posting_kit_text(ctest_t *test, const char *left, const char *right, int line) {
    POSTING_KIT_JUDGE.is_text(test, left, right, __BASE_FILE__, line, "left", "right");
}

#endif
