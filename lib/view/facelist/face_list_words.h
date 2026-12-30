#ifndef LIB_VIEW_FACELIST_FACE_LIST_WORDS_H
#define LIB_VIEW_FACELIST_FACE_LIST_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { FACE_LIST_FOOT_BYTES = 512, FACE_LIST_THING_BYTES = 80, FACE_LIST_MORE_BYTES = 64 };

typedef struct face_list_foot {
    core_str_t ask;
    core_str_t without;
    core_str_t thing;
} face_list_foot;

__attribute__((warn_unused_result)) bool face_list_more(uint64_t rest, core_buf_t *out);
__attribute__((warn_unused_result)) bool face_list_empty(core_str_t words, core_str_t plural, core_buf_t *out);
__attribute__((warn_unused_result)) bool face_list_foot_write(const face_list_foot *foot, core_buf_t *out);
__attribute__((warn_unused_result)) bool face_list_foot_sound(const face_list_foot *foot);

#endif
