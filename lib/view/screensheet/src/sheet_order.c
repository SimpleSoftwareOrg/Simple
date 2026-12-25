#include <string.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

static bool screensheet_among(const screensheet_name *names, uint8_t count, core_str_t name) {
    return screensheet_find(names, count, name) < count;
}

void screensheet_remember(screensheet_work *work) {
    const screensheet *sheet = &work->room->sheet;
    screensheet_old *old = &work->room->old;
    memset(old, 0, sizeof *old);
    memcpy(old->order, sheet->order, sizeof old->order);
    memcpy(old->added, sheet->added, sizeof old->added);
    old->has_order = sheet->has_order;
    old->order_count = sheet->order_count;
    old->added_count = sheet->added_count;
}

void screensheet_write_order(screensheet_work *work) {
    const screensheet_shown *shown = &work->room->laid.shown;
    const screensheet_old *old = &work->room->old;
    screensheet *sheet = &work->room->sheet;
    memset(sheet->order, 0, sizeof sheet->order);
    memcpy(sheet->order, shown->names, shown->count * sizeof shown->names[0]);
    sheet->order_count = shown->count;
    for (uint8_t index = 0; index < old->order_count; index++) {
        core_str_t name = screensheet_name_text(&old->order[index]);
        if (screensheet_among(sheet->order, sheet->order_count, name)) continue;
        uint8_t place = screensheet_behind(old->order, index, sheet->order, sheet->order_count);
        if (!screensheet_insert(sheet->order, &sheet->order_count, place, name)) break;
    }
    sheet->has_order = sheet->order_count > 0 ? 1 : 0;
}

static bool screensheet_placed(const screenline *line, core_str_t name) {
    if (line->word != SCREENLINE_MOVE && line->word != SCREENLINE_ADD) return false;
    return core_str_eq(name, line->name) || core_str_eq(name, line->target);
}

void screensheet_leave_new(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    const screensheet_old *old = &work->room->old;
    for (uint8_t index = old->has_order != 0 ? sheet->order_count : 0; index > 0; index--) {
        core_str_t name = screensheet_name_text(&sheet->order[index - 1]);
        if (screensheet_among(old->order, old->order_count, name) || screensheet_placed(work->line, name)) continue;
        (void)screensheet_drop_name(sheet->order, &sheet->order_count, name);
    }
    sheet->has_order = sheet->order_count > 0 ? 1 : 0;
    for (uint8_t index = sheet->added_count; index > 0; index--) {
        core_str_t name = screensheet_name_text(&sheet->added[index - 1]);
        if (screensheet_among(old->added, old->added_count, name) || screensheet_placed(work->line, name)) continue;
        (void)screensheet_drop_name(sheet->added, &sheet->added_count, name);
    }
}

void screensheet_leave_missing(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    const screensheet_shown *shown = &work->room->laid.shown;
    for (uint8_t index = sheet->order_count; index > 0; index--) {
        core_str_t name = screensheet_name_text(&sheet->order[index - 1]);
        if (screensheet_among(shown->names, shown->count, name)) continue;
        (void)screensheet_drop_name(sheet->added, &sheet->added_count, name);
        (void)screensheet_drop_name(sheet->order, &sheet->order_count, name);
    }
    sheet->has_order = sheet->order_count > 0 ? 1 : 0;
}
