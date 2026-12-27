#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_JUDGE_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_JUDGE_H

#include <stddef.h>
#include <stdint.h>

#include "systems/posting/system/tests/posting_kit_type.h"

typedef struct posting_kit_judge {
    void (*is_true)(ctest_t *test, int is_right, const char *file, int line, const char *words);
    void (*is_i64)(ctest_t *test, int64_t left, int64_t right, const char *file, int line, const char *left_words, const char *right_words);
    void (*is_u64)(ctest_t *test, uint64_t left, uint64_t right, const char *file, int line, const char *left_words, const char *right_words);
    void (*is_text)(ctest_t *test, const char *left, const char *right, const char *file, int line, const char *left_words, const char *right_words);
    void (*is_bytes)(ctest_t *test, const void *left, size_t left_bytes, const void *right, size_t right_bytes, const char *file, int line,
                     const char *left_words, const char *right_words);
} posting_kit_judge;

extern const posting_kit_judge POSTING_KIT_JUDGE;

#endif
