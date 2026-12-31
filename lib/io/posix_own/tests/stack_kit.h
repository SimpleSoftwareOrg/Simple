#ifndef LIB_IO_POSIX_OWN_TESTS_STACK_KIT_H
#define LIB_IO_POSIX_OWN_TESTS_STACK_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_own/posix_own.h"

enum { STACK_KIT_WORDS = POWN_STACK_MOST / 8 - 2048, STACK_KIT_DEEP_WORDS = POWN_STACK_MOST / 8 + 2048 };

void stack_kit_paint(uintptr_t word, size_t words);
__attribute__((warn_unused_result)) size_t stack_kit_left(uintptr_t word);

#endif
