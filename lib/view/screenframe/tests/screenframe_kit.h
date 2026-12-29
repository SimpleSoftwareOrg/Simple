#ifndef LIB_VIEW_SCREENFRAME_TESTS_SCREENFRAME_KIT_H
#define LIB_VIEW_SCREENFRAME_TESTS_SCREENFRAME_KIT_H

#include "lib/view/screenframe/screenframe.h"

__attribute__((warn_unused_result)) const char *screenframe_kit_file(void);
__attribute__((warn_unused_result)) bool screenframe_kit_read(screenframe_signs *signs, core_str_t file);
__attribute__((warn_unused_result)) screenframe_letters screenframe_kit_letters(const char *weight);
__attribute__((warn_unused_result)) screenframe_showing screenframe_kit_judge(const char *text);
__attribute__((warn_unused_result)) bool screenframe_kit_part(core_str_t words, uint32_t line, uint32_t number, screenframe_part *part);
__attribute__((warn_unused_result)) const char *screenframe_kit_piece(const screenframe_part *part, uint32_t piece);

#endif
