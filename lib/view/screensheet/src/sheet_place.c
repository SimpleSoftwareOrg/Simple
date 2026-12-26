#include <stddef.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

static bool screensheet_names_page(core_str_t target) {
    return core_str_eq(target, core_str_from_cstr("."));
}

static bool screensheet_on_page(const screensheet_shown *shown, core_str_t name) {
    return screensheet_find(shown->names, shown->count, name) < shown->count;
}

static uint8_t screensheet_target_place(const screensheet_shown *shown, const screenline *line) {
    bool is_top = line->side == SCREENLINE_TOP;
    if (line->side == SCREENLINE_NOWHERE) return shown->count;
    if (screensheet_names_page(line->target)) return is_top ? 0 : shown->count;
    uint8_t place = screensheet_find(shown->names, shown->count, line->target);
    return (is_top ? place : place + 1) & UINT8_MAX;
}

static uint16_t screensheet_target_known(screensheet_work *work) {
    const screenline *line = work->line;
    if (screensheet_names_page(line->target) || screensheet_on_page(&work->room->laid.shown, line->target)) return SCREENREASON_NONE;
    work->room->fault.name = line->target;
    return SCREENREASON_TARGET;
}

static uint16_t screensheet_stand_at(screensheet_work *work) {
    screensheet_shown *shown = &work->room->laid.shown;
    uint8_t place = screensheet_target_place(shown, work->line);
    if (!screensheet_insert(shown->names, &shown->count, place, work->line->name)) {
        return screensheet_refuse_count(work, SCREENREASON_FULL, SCREENSHEET_NAMES);
    }
    screensheet_write_order(work);
    return SCREENREASON_NONE;
}

uint16_t screensheet_move(screensheet_work *work) {
    screensheet_shown *shown = &work->room->laid.shown;
    const screenline *line = work->line;
    if (!screensheet_on_page(shown, line->name)) return SCREENREASON_NOT_SHOWN;
    uint16_t reason = screensheet_target_known(work);
    if (reason != SCREENREASON_NONE) return reason;
    if (core_str_eq(line->name, line->target)) return SCREENREASON_SAME;
    if (!screensheet_drop_name(shown->names, &shown->count, line->name)) return SCREENREASON_NOT_SHOWN;
    return screensheet_stand_at(work);
}

static bool screensheet_may_stand(const screenblock_row *row, const screenblock_page *page) {
    bool needs_place = row->needs_place != NULL && row->needs_place[0] != '\0';
    if (!needs_place || row->page_count == 0) return true;
    for (uint8_t index = 0; index < row->page_count; index++) {
        if (core_str_eq(core_str_from_cstr(row->pages[index]), core_str_from_cstr(page->name))) return true;
    }
    return false;
}

static uint16_t screensheet_keep_shown(screensheet_work *work) {
    if (work->line->side != SCREENLINE_NOWHERE) return SCREENREASON_ALREADY;
    screensheet_write_order(work);
    return SCREENREASON_NONE;
}

static uint16_t screensheet_has_block(const screensheet_work *work) {
    const screenblock_row *row = screensheet_row_of(work->asked->blocks, work->line->name);
    if (row == NULL) return SCREENREASON_NO_BLOCK;
    if (screensheet_on_page(&work->room->laid.base, work->line->name)) return SCREENREASON_NONE;
    return screensheet_may_stand(row, work->asked->page) ? SCREENREASON_NONE : SCREENREASON_PLACE;
}

static uint16_t screensheet_can_add(screensheet_work *work) {
    if (work->line->side != SCREENLINE_NOWHERE) return screensheet_target_known(work);
    return SCREENREASON_NONE;
}

static bool screensheet_reopen(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    if (work->line->side != SCREENLINE_NOWHERE) return false;
    return screensheet_drop_name(sheet->closed, &sheet->closed_count, work->line->name);
}

static uint16_t screensheet_bring(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    core_str_t name = work->line->name;
    bool is_base = screensheet_on_page(&work->room->laid.base, name);
    (void)screensheet_drop_name(sheet->closed, &sheet->closed_count, name);
    if (!is_base && !screensheet_insert_sorted(sheet->added, &sheet->added_count, SCREENSHEET_BLOCKS, name)) {
        return screensheet_refuse_count(work, SCREENREASON_ADDED, SCREENSHEET_BLOCKS);
    }
    if (is_base && work->line->side == SCREENLINE_NOWHERE) return SCREENREASON_NONE;
    return screensheet_stand_at(work);
}

uint16_t screensheet_add(screensheet_work *work) {
    const screensheet_shown *shown = &work->room->laid.shown;
    if (screensheet_on_page(shown, work->line->name)) return screensheet_keep_shown(work);
    uint16_t reason = screensheet_has_block(work);
    if (reason != SCREENREASON_NONE) return screensheet_reopen(work) ? SCREENREASON_NONE : reason;
    reason = screensheet_can_add(work);
    if (reason != SCREENREASON_NONE) return reason;
    uint16_t most = screensheet_most(work->asked->page);
    if (shown->count >= most) return screensheet_refuse_count(work, SCREENREASON_FULL, most);
    return screensheet_bring(work);
}

uint16_t screensheet_close(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    core_str_t name = work->line->name;
    bool was_ordered = screensheet_drop_name(sheet->order, &sheet->order_count, name);
    bool was_added = screensheet_drop_name(sheet->added, &sheet->added_count, name);
    if (!was_ordered && !was_added && !screensheet_on_page(&work->room->laid.shown, name)) return SCREENREASON_NOT_SHOWN;
    (void)screensheet_drop_name(work->room->old.order, &work->room->old.order_count, name);
    if (!screensheet_on_page(&work->room->laid.base, name)) return SCREENREASON_NONE;
    if (screensheet_insert_sorted(sheet->closed, &sheet->closed_count, SCREENSHEET_NAMES, name)) return SCREENREASON_NONE;
    return screensheet_refuse_count(work, SCREENREASON_CLOSED, SCREENSHEET_NAMES);
}
