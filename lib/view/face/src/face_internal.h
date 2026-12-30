#ifndef LIB_VIEW_FACE_SRC_FACE_INTERNAL_H
#define LIB_VIEW_FACE_SRC_FACE_INTERNAL_H

#include <stdbool.h>

#include "lib/view/face/face.h"

__attribute__((warn_unused_result)) bool face_name_sound(const char *name);
__attribute__((warn_unused_result)) bool face_line_sound(const char *line, uint32_t most);
__attribute__((warn_unused_result)) bool face_same(const char *one, const char *other);
__attribute__((warn_unused_result)) face_fault face_argument_check(const face_argument *argument);
__attribute__((warn_unused_result)) face_fault face_schema_check(const face_look *look, const char *schema, core_arena_t *arena);

#endif
