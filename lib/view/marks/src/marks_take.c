#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/view/marks/marks.h"

static bool take_is_sound(core_str_t name) {
    const unsigned char *signs = (const unsigned char *)name.ptr;
    if (name.len == 0 || name.len > MARKS_NAME_MAX) return false;
    for (size_t index = 0; index < name.len; index++) {
        unsigned char sign = signs[index];
        if (sign < '!' || sign > '~' || sign == '"' || sign == '\\') return false;
    }
    return true;
}

static bool take_parts_are_sound(const marks_parts *parts) {
    if (parts == NULL) return true;
    if (parts->count > MARKS_PARTS_MAX) return false;
    for (uint32_t index = 0; index < parts->count; index++) {
        const marks_part *part = &parts->rows[index];
        if (!take_is_sound(part->name)) return false;
        if (part->kind.len != 0 && !take_is_sound(part->kind)) return false;
    }
    return true;
}

static marks_rc take_page_fault(const marks_press *press) {
    if (press->variant == 0 || press->variant > MARKS_VARIANTS_MAX) return MARKS_BAD_PAGE;
    if (!take_is_sound(press->screen)) return MARKS_BAD_PAGE;
    if (press->width == 0 || press->width > MARKS_PIXELS_MAX) return MARKS_BAD_WIDTH;
    return MARKS_TAKEN;
}

static marks_rc take_fault(const marks_press *press) {
    marks_rc page = take_page_fault(press);
    if (page != MARKS_TAKEN) return page;
    if (press->place.across > MARKS_WHOLE || press->place.down > MARKS_WHOLE) return MARKS_BAD_PLACE;
    if (!take_parts_are_sound(press->parts)) return MARKS_BAD_PART;
    if (press->text.len > MARKS_TEXT_MAX || core_str_trim(press->text).len == 0) return MARKS_BAD_TEXT;
    return MARKS_TAKEN;
}

static marks_rc take_list_fault(const marks_list *list, const marks_press *press) {
    if (list->count == 0) return MARKS_TAKEN;
    if (list->marks[0].variant != press->variant) return MARKS_OTHER_PAGE;
    if (!core_str_eq(list->marks[0].screen, press->screen)) return MARKS_OTHER_PAGE;
    if (list->count >= MARKS_MAX) return MARKS_FULL;
    return list->marks[list->count - 1].number == UINT32_MAX ? MARKS_FULL : MARKS_TAKEN;
}

static void take_parts(marks_mark *mark, const marks_parts *parts) {
    if (parts == NULL) return;
    for (uint32_t index = 0; index < parts->count; index++) mark->parts.rows[index] = parts->rows[index];
    mark->parts.count = parts->count;
    mark->parts.beside = parts->beside;
}

marks_rc marks_take(marks_list *list, const marks_press *press) {
    marks_rc fault = take_fault(press);
    if (fault == MARKS_TAKEN) fault = take_list_fault(list, press);
    if (fault != MARKS_TAKEN) return fault;
    marks_mark *mark = &list->marks[list->count];
    memset(mark, 0, sizeof *mark);
    mark->screen = press->screen;
    mark->text = press->text;
    mark->place = press->place;
    mark->variant = press->variant;
    mark->width = press->width;
    mark->number = list->count == 0 ? 1 : list->marks[list->count - 1].number + 1;
    take_parts(mark, press->parts);
    list->count++;
    return MARKS_TAKEN;
}
