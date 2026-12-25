#ifndef LIB_DS_READERS_TESTS_READERS_KIT_H
#define LIB_DS_READERS_TESTS_READERS_KIT_H

#include <stdint.h>

#include "lib/ds/readers/readers.h"

enum { READERS_KIT_AUTHOR = 5, READERS_KIT_MODEL = 11, READERS_KIT_PLAIN = 3, READERS_KIT_WORDS = 6 };

readers_who readers_kit_author(void);
readers_change readers_kit_change(uint32_t modules);
readers_word *readers_kit_word(readers_change *facts, uint32_t which);
const char *readers_kit_told(const readers_answer *answer);

#endif
