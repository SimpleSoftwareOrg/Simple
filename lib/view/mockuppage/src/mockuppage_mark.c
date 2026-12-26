#include <string.h>

#include "lib/view/mockuppage/src/mockuppage_internal.h"

_Static_assert((size_t)MOCKUP_AROUND_MAX <= (size_t)MARKS_PARTS_MAX, "every part around a part fits a mark");

static void mark_copy(marks_parts *parts, const mockup_parts *found) {
    for (uint32_t index = 0; index < found->count; index++) {
        parts->rows[index].name = found->rows[index].name;
        parts->rows[index].kind = found->rows[index].kind;
        parts->rows[index].label = found->rows[index].label;
    }
    parts->count = found->count;
}

bool mockuppage_marked(const mockuppage_eyes *eyes, const mockuppage_remark *remark, marks_parts *parts, marks_press *press) {
    const mockuppage_spot *spot = &remark->spot;
    const mockup_look look = {.set = eyes->set, .room = eyes->room, .variant = spot->variant, .screen = spot->screen};
    memset(parts, 0, sizeof *parts);
    memset(press, 0, sizeof *press);
    if (spot->screen >= eyes->set->screen_count) return false;
    if (spot->part[0] != '\0') {
        if (!mockup_parents(&look, mockuppage_str(spot->part), eyes->found)) return false;
        mark_copy(parts, eyes->found);
        press->parts = parts;
    }
    press->screen = mockuppage_str(eyes->set->screens[spot->screen]);
    press->text = mockuppage_str(remark->text);
    press->place = spot->place;
    press->variant = spot->variant;
    press->width = spot->width;
    return true;
}
