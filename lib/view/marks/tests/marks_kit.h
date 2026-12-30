#ifndef LIB_VIEW_MARKS_TESTS_MARKS_KIT_H
#define LIB_VIEW_MARKS_TESTS_MARKS_KIT_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/marks/marks.h"

enum { MARKS_KIT_PAGE = 7, MARKS_KIT_WIDE = 390, MARKS_KIT_HIGH = 844 };

typedef struct marks_kit_row {
    const char *name;
    const char *kind;
    const char *label;
    int32_t left;
    int32_t top;
    uint32_t width;
    uint32_t height;
} marks_kit_row;

extern const marks_kit_row marks_kit_rows[MARKS_KIT_PAGE];

__attribute__((warn_unused_result)) marks_picture marks_kit_draw(const marks_kit_row *rows, uint32_t count, uint32_t width, uint32_t height);
__attribute__((warn_unused_result)) marks_picture marks_kit_page(void);
__attribute__((warn_unused_result)) const char *marks_kit_names(const marks_parts *parts);
__attribute__((warn_unused_result)) const char *marks_kit_found(marks_picture picture, uint32_t across, uint32_t down);
__attribute__((warn_unused_result)) marks_press marks_kit_press(void);
__attribute__((warn_unused_result)) marks_part marks_kit_part(const char *name, const char *kind, const char *label);
__attribute__((warn_unused_result)) const char *marks_kit_line(const marks_mark *mark);

#endif
