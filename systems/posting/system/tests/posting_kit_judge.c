#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_kit_judge.h"

const posting_kit_judge POSTING_KIT_JUDGE = {.is_true = ctest_check, .is_i64 = ctest_check_i64, .is_u64 = ctest_check_u64,
                                             .is_text = ctest_check_str, .is_bytes = ctest_check_mem};
