#include <stddef.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/view/screensheet/src/screensheet_internal.h"

const screenblock_setting *screensheet_setting_of(const screenblock_row *row, core_str_t key) {
    for (uint8_t index = 0; index < row->setting_count; index++) {
        if (core_str_eq(core_str_from_cstr(row->settings[index].key), key)) return &row->settings[index];
    }
    return NULL;
}

static bool screensheet_number_fits(const screenblock_setting *setting, core_str_t value) {
    uint64_t number = 0;
    if (value.len > 1 && value.ptr[0] == '0') return false;
    if (!core_parse_u64(value, &number) || number < setting->least || number > setting->most) return false;
    return setting->step == 0 || (number - setting->least) % setting->step == 0;
}

bool screensheet_value_fits(const screenblock_setting *setting, core_str_t value) {
    if (!screenline_is_value(value)) return false;
    if (setting->kind == SCREENBLOCK_FROM_READ) return true;
    if (setting->kind == SCREENBLOCK_NUMBER) return screensheet_number_fits(setting, value);
    if (setting->kind != SCREENBLOCK_CHOICE) return false;
    for (uint8_t index = 0; index < setting->choice_count; index++) {
        if (core_str_eq(core_str_from_cstr(setting->choices[index]), value)) return true;
    }
    return false;
}

static bool screensheet_is_standard(core_str_t value) {
    return core_str_eq(value, core_str_from_cstr("standard"));
}

static bool screensheet_named_shown(const screensheet_work *work) {
    const screensheet_shown *shown = &work->room->laid.shown;
    return screensheet_find(shown->names, shown->count, work->line->name) < shown->count;
}

static uint8_t screensheet_set_place(const screensheet *sheet, const screenline *line, bool *is_there) {
    *is_there = false;
    for (uint8_t index = 0; index < sheet->set_count; index++) {
        int8_t block = screensheet_compare(screensheet_name_text(&sheet->sets[index].block), line->name);
        int8_t order = block != 0 ? block : screensheet_compare(screensheet_name_text(&sheet->sets[index].key), line->key);
        *is_there = order == 0;
        if (order >= 0) return index;
    }
    return sheet->set_count;
}

static void screensheet_drop_set(screensheet *sheet, uint8_t place) {
    memmove(&sheet->sets[place], &sheet->sets[place + 1], (size_t)(sheet->set_count - place - 1) * sizeof sheet->sets[0]);
    sheet->set_count--;
}

static uint16_t screensheet_keep_set(screensheet_work *work, uint8_t place, bool is_there) {
    screensheet *sheet = &work->room->sheet;
    screensheet_set *set = &sheet->sets[place];
    if (!is_there) {
        if (sheet->set_count >= SCREENSHEET_SETS) return screensheet_refuse_count(work, SCREENREASON_SETS, SCREENSHEET_SETS);
        memmove(set + 1, set, (size_t)(sheet->set_count - place) * sizeof *set);
        sheet->set_count++;
        screensheet_put_text(set->block.text, sizeof set->block.text, work->line->name);
        screensheet_put_text(set->key.text, sizeof set->key.text, work->line->key);
    }
    screensheet_put_text(set->value, sizeof set->value, work->line->value);
    return SCREENREASON_NONE;
}

static uint16_t screensheet_allowed(screensheet_work *work) {
    screensheet_fault *fault = &work->room->fault;
    fault->row = screensheet_row_of(work->asked->blocks, work->line->name);
    if (fault->row == NULL) return SCREENREASON_NO_BLOCK;
    fault->setting = screensheet_setting_of(fault->row, work->line->key);
    if (fault->setting == NULL) return SCREENREASON_KEY;
    if (screensheet_is_standard(work->line->value) || screensheet_value_fits(fault->setting, work->line->value)) return SCREENREASON_NONE;
    return SCREENREASON_VALUE;
}

static uint16_t screensheet_follow_order(const screensheet_asked *asked, screensheet *sheet) {
    if (sheet->has_order == 0 || screensheet_free_page(asked->page, asked->club)) return SCREENREASON_SAME;
    sheet->has_order = 0;
    sheet->order_count = 0;
    return SCREENREASON_NONE;
}

uint16_t screensheet_change_set(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    bool is_there = false;
    if (core_str_eq(work->line->name, core_str_from_cstr("."))) return screensheet_follow_order(work->asked, sheet);
    uint8_t place = screensheet_set_place(sheet, work->line, &is_there);
    if (is_there && screensheet_is_standard(work->line->value)) {
        screensheet_drop_set(sheet, place);
        return SCREENREASON_NONE;
    }
    if (!screensheet_named_shown(work)) return SCREENREASON_NOT_SHOWN;
    uint16_t reason = screensheet_allowed(work);
    if (reason != SCREENREASON_NONE || screensheet_is_standard(work->line->value)) return reason;
    return screensheet_keep_set(work, place, is_there);
}

static uint8_t screensheet_size_place(const screensheet *sheet, core_str_t name, bool *is_there) {
    *is_there = false;
    for (uint8_t index = 0; index < sheet->size_count; index++) {
        int8_t order = screensheet_compare(screensheet_name_text(&sheet->sizes[index].block), name);
        *is_there = order == 0;
        if (order >= 0) return index;
    }
    return sheet->size_count;
}

static void screensheet_drop_size(screensheet *sheet, uint8_t place) {
    memmove(&sheet->sizes[place], &sheet->sizes[place + 1], (size_t)(sheet->size_count - place - 1) * sizeof sheet->sizes[0]);
    sheet->size_count--;
}

uint16_t screensheet_change_size(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    bool is_there = false;
    uint8_t place = screensheet_size_place(sheet, work->line->name, &is_there);
    if (is_there && screensheet_is_standard(work->line->value)) {
        screensheet_drop_size(sheet, place);
        return SCREENREASON_NONE;
    }
    if (!screensheet_named_shown(work)) return SCREENREASON_NOT_SHOWN;
    if (screensheet_is_standard(work->line->value)) return SCREENREASON_NONE;
    screensheet_size *size = &sheet->sizes[place];
    if (!is_there) {
        if (sheet->size_count >= SCREENSHEET_SIZES) return screensheet_refuse_count(work, SCREENREASON_SIZES, SCREENSHEET_SIZES);
        memmove(size + 1, size, (size_t)(sheet->size_count - place) * sizeof *size);
        sheet->size_count++;
        screensheet_put_text(size->block.text, sizeof size->block.text, work->line->name);
    }
    size->width = screensheet_width_of(work->line->value);
    return SCREENREASON_NONE;
}

uint16_t screensheet_change_title(screensheet_work *work) {
    screensheet *sheet = &work->room->sheet;
    if (!screensheet_free_page(work->asked->page, work->asked->club)) return SCREENREASON_CLUB_TITLE;
    if (work->line->words.len > sizeof sheet->title) return SCREENREASON_TITLE;
    screensheet_put_text(sheet->title, sizeof sheet->title, work->line->words);
    sheet->title_bytes = work->line->words.len & UINT8_MAX;
    return SCREENREASON_NONE;
}
