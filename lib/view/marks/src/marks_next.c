#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/marks/marks.h"

static bool next_is_there(const marks_names *page, core_str_t name) {
    for (uint32_t index = 0; index < page->count; index++) {
        if (core_str_eq(page->names[index], name)) return true;
    }
    return false;
}

static marks_fate next_fate(const marks_parts *parts, const marks_names *page) {
    marks_fate fate = {.state = MARKS_PLACE_ONLY, .around = 0};
    if (parts->count == 0) return fate;
    while (fate.around < parts->count && !next_is_there(page, parts->rows[fate.around].name)) fate.around++;
    fate.state = fate.around == 0 ? MARKS_STILL_THERE : MARKS_GONE;
    return fate;
}

uint32_t marks_next(const marks_list *list, const marks_names *page, marks_fate *fates) {
    uint32_t gone = 0;
    for (uint32_t index = 0; index < list->count; index++) {
        fates[index] = next_fate(&list->marks[index].parts, page);
        if (fates[index].state == MARKS_GONE) gone++;
    }
    return gone;
}
