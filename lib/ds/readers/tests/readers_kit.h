#ifndef LIB_DS_READERS_TESTS_READERS_KIT_H
#define LIB_DS_READERS_TESTS_READERS_KIT_H

#include <stdint.h>

#include "lib/ds/readers/readers.h"

enum { READERS_KIT_AUTHOR = 5, READERS_KIT_MODEL = 11, READERS_KIT_PLAIN = 3, READERS_KIT_WORDS = 6 };

__attribute__((warn_unused_result)) readers_who readers_kit_author(void);
__attribute__((warn_unused_result)) readers_change readers_kit_change(uint32_t modules);
__attribute__((warn_unused_result)) readers_word *readers_kit_word(readers_change *facts, uint32_t which);
__attribute__((warn_unused_result)) const char *readers_kit_told(const readers_answer *answer);

#endif
