#ifndef LIB_VIEW_SCREENLINE_SRC_SCREENLINE_INTERNAL_H
#define LIB_VIEW_SCREENLINE_SRC_SCREENLINE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/screenline/screenline.h"

__attribute__((warn_unused_result)) bool screenline_take_word(core_str_t *rest, core_str_t *word);
__attribute__((warn_unused_result)) bool screenline_is_source(core_str_t text);
__attribute__((warn_unused_result)) bool screenline_is_count(core_str_t text, uint32_t *number);
__attribute__((warn_unused_result)) bool screenline_word_find(core_str_t word, uint8_t *found);
__attribute__((warn_unused_result)) core_str_t screenline_word_text(uint8_t word);
__attribute__((warn_unused_result)) bool screenline_word_later(core_str_t word);

#endif
