#ifndef LIB_VIEW_SCREENFRAME_SRC_SCREENFRAME_INTERNAL_H
#define LIB_VIEW_SCREENFRAME_SRC_SCREENFRAME_INTERNAL_H

#include "lib/view/screenframe/screenframe.h"

enum { SCREENFRAME_SPACE = 0x20, SCREENFRAME_NO_BREAK_SPACE = 0xA0, SCREENFRAME_POINT_LAST = 0x10FFFF, SCREENFRAME_LINE_USED = 9, SCREENFRAME_LINE_WHOLE = 10 };

typedef struct screenframe_sign {
    size_t bytes;
    uint32_t point;
    uint8_t reserved[4];
} screenframe_sign;

typedef struct screenframe_measure {
    core_str_t text;
    const screenframe_signs *signs;
    const screenframe_face *face;
    uint32_t most;
    uint8_t reserved[4];
} screenframe_measure;

typedef struct screenframe_line {
    size_t start;
    size_t end;
    size_t next;
} screenframe_line;

__attribute__((warn_unused_result)) screenframe_sign screenframe_sign_at(core_str_t text, size_t place);
__attribute__((warn_unused_result)) bool screenframe_line_ends(core_str_t text, size_t place);
__attribute__((warn_unused_result)) bool screenframe_space(uint32_t point);
__attribute__((warn_unused_result)) bool screenframe_of_emoji(core_str_t text, size_t place, uint32_t point);
__attribute__((warn_unused_result)) bool screenframe_blank(const screenframe_signs *signs, uint32_t point);
__attribute__((warn_unused_result)) bool screenframe_like_space(const screenframe_signs *signs, uint32_t point);
__attribute__((warn_unused_result)) const screenframe_face *screenframe_face_of(const screenframe_letters *letters);
__attribute__((warn_unused_result)) uint64_t screenframe_width(const screenframe_signs *signs, const screenframe_face *face, uint32_t point);
__attribute__((warn_unused_result)) screenframe_line screenframe_line_at(const screenframe_measure *measure, size_t place);

#endif
