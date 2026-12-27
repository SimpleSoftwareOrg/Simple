#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_CHECKS_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_CHECKS_H

#include <stdint.h>

#include "systems/posting/system/tests/posting_kit_judge.h"

#define CHECK(test, is_right) POSTING_KIT_JUDGE.is_true((test), (is_right) ? 1 : 0, __FILE__, __LINE__, #is_right)
#define CHECK_EQ_I64(test, left, right) POSTING_KIT_JUDGE.is_i64((test), (int64_t)(left), (int64_t)(right), __FILE__, __LINE__, #left, #right)
#define CHECK_EQ_U64(test, left, right) POSTING_KIT_JUDGE.is_u64((test), (uint64_t)(left), (uint64_t)(right), __FILE__, __LINE__, #left, #right)
#define CHECK_EQ_STR(test, left, right) POSTING_KIT_JUDGE.is_text((test), (left), (right), __FILE__, __LINE__, #left, #right)
#define CHECK_EQ_MEM(test, left, left_bytes, right, right_bytes) \
    POSTING_KIT_JUDGE.is_bytes((test), (left), (left_bytes), (right), (right_bytes), __FILE__, __LINE__, #left, #right)

#endif
