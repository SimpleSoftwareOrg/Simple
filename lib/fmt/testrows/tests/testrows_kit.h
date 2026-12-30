#ifndef LIB_FMT_TESTROWS_TESTS_TESTROWS_KIT_H
#define LIB_FMT_TESTROWS_TESTS_TESTROWS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/testrows/testrows.h"

#define TESTROWS_KIT_TARGET "shop//lib/ds/kettle:kettle_test"
#define TESTROWS_KIT_ROOT "/work/slot-3/tree"
#define TESTROWS_KIT_END(text) "end not_run " TESTROWS_KIT_TARGET " - -:0:0 | " text "\n"
#define TESTROWS_KIT_EMPTY TESTROWS_KIT_END("the file is empty")
#define TESTROWS_KIT_BROKEN TESTROWS_KIT_END("a line cannot be read")
#define TESTROWS_KIT_CUT TESTROWS_KIT_END("the file ends too early")
#define TESTROWS_KIT_NUMBERS TESTROWS_KIT_END("the numbers at the end do not fit")
#define TESTROWS_KIT_BEHIND TESTROWS_KIT_END("there is something behind the end")
#define TESTROWS_KIT_TWO_WORDS TESTROWS_KIT_END("the two files do not say the same")

enum { TESTROWS_KIT_FILES = 12, TESTROWS_KIT_PIECE = 64, TESTROWS_KIT_WHOLE = 1 << 20 };

typedef struct testrows_kit_file {
    const char *name;
    testrows_form form;
    core_str_t text;
} testrows_kit_file;

__attribute__((warn_unused_result)) testrows_kit_file testrows_kit_file_at(size_t number);
__attribute__((warn_unused_result)) core_str_t testrows_kit_wanted(void);
__attribute__((warn_unused_result)) testrows_given testrows_kit_given(void);
void testrows_kit_put(core_buf_t *into, testrows_form form, core_str_t text, size_t piece);
__attribute__((warn_unused_result)) const char *testrows_kit_rows(testrows_form form, core_str_t text, size_t piece);
__attribute__((warn_unused_result)) uint64_t testrows_kit_left(void);
void testrows_kit_try(testrows_form form, const uint8_t *data, size_t size);

#endif
