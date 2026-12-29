#ifndef LIB_FMT_SPLICE_TESTS_SPLICE_KIT_H
#define LIB_FMT_SPLICE_TESTS_SPLICE_KIT_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/fmt/splice/splice.h"

enum { SPLICE_KIT_ROOM = 16384 };

__attribute__((warn_unused_result)) core_str_t splice_kit_text(const char *text);
__attribute__((warn_unused_result)) core_str_t splice_kit_part(core_str_t text, size_t from, size_t end);
__attribute__((warn_unused_result)) bool splice_kit_readable(core_str_t text);
__attribute__((warn_unused_result)) bool splice_kit_inside(core_str_t text, size_t place);
__attribute__((warn_unused_result)) splice_kind splice_kit_kind(core_str_t before, core_str_t after);
__attribute__((warn_unused_result)) splice_answer splice_kit_apply(core_str_t before, const splice_change *change, core_str_t *after);
__attribute__((warn_unused_result)) bool splice_kit_is_smallest(core_str_t before, core_str_t after, const splice_change *change);

#endif
