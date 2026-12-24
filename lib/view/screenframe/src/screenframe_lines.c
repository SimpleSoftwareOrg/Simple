#include "lib/view/screenframe/src/screenframe_internal.h"

static uint64_t line_with(const screenframe_measure *measure, uint64_t wide, uint32_t point) {
    uint64_t width = screenframe_width(measure->signs, measure->face, point);
    if (width == 0) width = SCREENFRAME_LETTER_UNITS;
    bool full = screenframe_space(point) ? wide > measure->most : wide + width > measure->most;
    return full ? 0 : wide + width;
}

screenframe_line screenframe_line_at(const screenframe_measure *measure, size_t place) {
    size_t here = place;
    size_t word = place;
    uint64_t wide = 0;
    while (here < measure->text.len) {
        if (screenframe_line_ends(measure->text, here)) return (screenframe_line){.start = place, .end = here, .next = here + 1};
        screenframe_sign sign = screenframe_sign_at(measure->text, here);
        wide = line_with(measure, wide, sign.point);
        if (wide == 0 && here > place) {
            size_t cut = word > place ? word : here;
            return (screenframe_line){.start = place, .end = cut, .next = cut};
        }
        here += sign.bytes == 0 ? 1 : sign.bytes;
        if (screenframe_space(sign.point)) word = here;
    }
    return (screenframe_line){.start = place, .end = here, .next = here};
}
