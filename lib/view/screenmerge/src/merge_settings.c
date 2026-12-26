#include <stddef.h>

#include "lib/view/screenmerge/src/screenmerge_internal.h"

static bool screenmerge_value_in(const screensheet *sheet, core_str_t block, const screenblock_setting *setting, core_str_t *text) {
    for (uint8_t index = 0; index < sheet->set_count; index++) {
        const screensheet_set *set = &sheet->sets[index];
        if (!core_str_eq(screensheet_name_text(&set->block), block)) continue;
        if (!core_str_eq(screensheet_name_text(&set->key), core_str_from_cstr(setting->key))) continue;
        core_str_t value = screensheet_value_text(set);
        if (!screensheet_value_fits(setting, value)) return false;
        *text = value;
        return true;
    }
    return false;
}

static bool screenmerge_width_in(const screensheet *sheet, core_str_t block, uint8_t *width) {
    for (uint8_t index = 0; index < sheet->size_count; index++) {
        if (!core_str_eq(screensheet_name_text(&sheet->sizes[index].block), block)) continue;
        *width = sheet->sizes[index].width;
        return true;
    }
    return false;
}

static core_str_t screenmerge_value_of(const screenmerge_room *room, core_str_t block, const screenblock_setting *setting) {
    core_str_t text = {NULL, 0};
    if (screenmerge_value_in(&room->club, block, setting, &text)) return text;
    if (screenmerge_value_in(&room->compiled, block, setting, &text)) return text;
    return core_str_from_cstr(setting->first == NULL ? "" : setting->first);
}

void screenmerge_settle_block(screenmerge_block *block, const screenmerge_room *room) {
    core_str_t name = screensheet_name_text(&block->name);
    const screenblock_row *row = block->row;
    for (uint8_t index = 0; index < row->setting_count && index < SCREENMERGE_VALUES; index++) {
        const screenblock_setting *setting = &row->settings[index];
        block->values[index] = (screenmerge_value){setting, screenmerge_value_of(room, name, setting)};
        block->value_count++;
    }
    block->width = SCREENSHEET_FULL;
    if (!screenmerge_width_in(&room->club, name, &block->width)) (void)screenmerge_width_in(&room->compiled, name, &block->width);
}

core_str_t screenmerge_title(const screenblock_page *page, const screenmerge_room *room) {
    if (room->club.title_bytes > 0) return (core_str_t){room->club.title, room->club.title_bytes};
    return core_str_from_cstr(page->title);
}
