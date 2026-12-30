#ifndef LIB_VIEW_SCREENASKS_TESTS_SCREENASKS_KIT_H
#define LIB_VIEW_SCREENASKS_TESTS_SCREENASKS_KIT_H

#include "lib/view/screenasks/screenasks.h"

enum { SCREENASKS_KIT_ASH = 7, SCREENASKS_KIT_ROBIN = 8, SCREENASKS_KIT_START = 1000000 };

__attribute__((warn_unused_result)) screenasks_number screenasks_kit_number(uint32_t seed);
__attribute__((warn_unused_result)) screenasks_question screenasks_kit_question(uint64_t person, uint32_t action);
__attribute__((warn_unused_result)) screenasks_press screenasks_kit_press(uint32_t seed, uint64_t person, uint64_t after);
__attribute__((warn_unused_result)) screenasks_opened screenasks_kit_open(screenasks_book *book, uint32_t seed, uint64_t person, uint64_t after);
__attribute__((warn_unused_result)) bool screenasks_kit_same(const screenasks_question *left, const screenasks_question *right);
__attribute__((warn_unused_result)) bool screenasks_kit_there(const screenasks_book *book, uint32_t seed, uint64_t person, uint64_t after);

#endif
