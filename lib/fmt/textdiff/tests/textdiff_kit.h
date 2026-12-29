#ifndef LIB_FMT_TEXTDIFF_TESTS_TEXTDIFF_KIT_H
#define LIB_FMT_TEXTDIFF_TESTS_TEXTDIFF_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { TEXTDIFF_KIT_LINES = 100 };

__attribute__((warn_unused_result)) textdiff_ask textdiff_kit_ask(core_str_t old_text, core_str_t new_text);
__attribute__((warn_unused_result)) textdiff_answer textdiff_kit_write(const textdiff_ask *ask, core_buf_t *into);
__attribute__((warn_unused_result)) textdiff_counts textdiff_kit_counts(void);

__attribute__((warn_unused_result)) bool textdiff_kit_apply(core_str_t old_text, core_str_t patch, core_buf_t *into);
__attribute__((warn_unused_result)) textdiff_counts textdiff_kit_marked(void);
__attribute__((warn_unused_result)) uint32_t textdiff_kit_smallest(core_str_t old_text, core_str_t new_text);

#endif
