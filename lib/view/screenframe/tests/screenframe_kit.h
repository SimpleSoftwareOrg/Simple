#ifndef LIB_VIEW_SCREENFRAME_TESTS_SCREENFRAME_KIT_H
#define LIB_VIEW_SCREENFRAME_TESTS_SCREENFRAME_KIT_H

#include "lib/view/screenframe/screenframe.h"

const char *screenframe_kit_file(void);
bool screenframe_kit_read(screenframe_signs *signs, core_str_t file);
screenframe_letters screenframe_kit_letters(const char *weight);
screenframe_showing screenframe_kit_judge(const char *text);
bool screenframe_kit_part(core_str_t words, uint32_t line, uint32_t number, screenframe_part *part);
const char *screenframe_kit_piece(const screenframe_part *part, uint32_t piece);

#endif
