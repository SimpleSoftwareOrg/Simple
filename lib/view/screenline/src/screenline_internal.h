#ifndef LIB_VIEW_SCREENLINE_SRC_SCREENLINE_INTERNAL_H
#define LIB_VIEW_SCREENLINE_SRC_SCREENLINE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/screenline/screenline.h"

bool screenline_take_word(core_str_t *rest, core_str_t *word);
bool screenline_is_value(core_str_t text);
bool screenline_is_source(core_str_t text);
bool screenline_is_count(core_str_t text, uint32_t *number);
bool screenline_word_find(core_str_t word, uint8_t *found);
core_str_t screenline_word_text(uint8_t word);
bool screenline_word_later(core_str_t word);

#endif
