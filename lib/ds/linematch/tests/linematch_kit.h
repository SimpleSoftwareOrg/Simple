#ifndef LIB_DS_LINEMATCH_TESTS_LINEMATCH_KIT_H
#define LIB_DS_LINEMATCH_TESTS_LINEMATCH_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/linematch/linematch.h"

linematch_rc linematch_kit_compile(core_str_t pattern, core_str_t kind);
linematch_rc linematch_kit_read(const char *pattern, const char *kind);
bool linematch_kit_find(core_str_t line, size_t from);
bool linematch_kit_full(core_str_t line, uint32_t *begin, uint32_t *end);
bool linematch_kit_sound(size_t from, size_t length);
bool linematch_kit_empty(void);
const linematch_program *linematch_kit_program(void);
const linematch_memory *linematch_kit_memory(void);

#endif
