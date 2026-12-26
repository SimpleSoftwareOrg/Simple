#ifndef LIB_FMT_RESULTSAY_TESTS_RESULTSAY_KIT_H
#define LIB_FMT_RESULTSAY_TESTS_RESULTSAY_KIT_H

#include <stdint.h>

#include "lib/fmt/resultsay/resultsay.h"

enum {
    RESULTSAY_KIT_CASES = 12
};

extern const resultsay_result resultsay_kit_results[RESULTSAY_KIT_CASES];

core_str_t resultsay_kit_text(uint32_t number);

core_str_t resultsay_kit_say(const resultsay_result *result);

resultsay_result resultsay_kit_base(void);

testrows_row resultsay_kit_error(const char *file, uint32_t line, uint32_t column, const char *text);

testrows_row resultsay_kit_test(const char *target, const char *name, const char *text);

#endif
