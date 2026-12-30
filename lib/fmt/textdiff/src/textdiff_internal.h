#ifndef LIB_FMT_TEXTDIFF_SRC_TEXTDIFF_INTERNAL_H
#define LIB_FMT_TEXTDIFF_SRC_TEXTDIFF_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/textdiff.h"

__attribute__((warn_unused_result)) uint32_t textdiff_smaller(uint32_t one, uint32_t other);
__attribute__((warn_unused_result)) core_str_t textdiff_line(const textdiff_side *side, uint32_t index);
__attribute__((warn_unused_result)) bool textdiff_split(textdiff_side *side, core_str_t text);

void textdiff_find_kinds(textdiff *diff, uint32_t front, uint32_t back);
void textdiff_compare(textdiff *diff);
void textdiff_settle(textdiff_side *side, textdiff_side *others);

void textdiff_put_piece(textdiff_print *print, core_str_t piece);
__attribute__((warn_unused_result)) bool textdiff_open_hunk(textdiff *diff);

#endif
