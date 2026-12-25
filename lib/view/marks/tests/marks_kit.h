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

marks_picture marks_kit_draw(const marks_kit_row *rows, uint32_t count, uint32_t width, uint32_t height);
marks_picture marks_kit_page(void);
const char *marks_kit_names(const marks_parts *parts);
const char *marks_kit_found(marks_picture picture, uint32_t across, uint32_t down);
marks_press marks_kit_press(void);
marks_part marks_kit_part(const char *name, const char *kind, const char *label);
const char *marks_kit_line(const marks_mark *mark);

#endif
