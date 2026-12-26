#ifndef LIB_FMT_TEXTDIFF_TESTS_TEXTDIFF_KIT_H
#define LIB_FMT_TEXTDIFF_TESTS_TEXTDIFF_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { TEXTDIFF_KIT_LINES = 100 };

textdiff_ask textdiff_kit_ask(core_str_t old_text, core_str_t new_text);
textdiff_answer textdiff_kit_write(const textdiff_ask *ask, core_buf_t *into);
textdiff_counts textdiff_kit_counts(void);

bool textdiff_kit_apply(core_str_t old_text, core_str_t patch, core_buf_t *into);
textdiff_counts textdiff_kit_marked(void);
uint32_t textdiff_kit_smallest(core_str_t old_text, core_str_t new_text);

#endif
