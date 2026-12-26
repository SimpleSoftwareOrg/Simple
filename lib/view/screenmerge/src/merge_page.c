#include <stddef.h>
#include <string.h>

#include "lib/view/screenmerge/src/screenmerge_internal.h"

static bool screenmerge_read(screensheet *sheet, core_str_t text, size_t sheet_max) {
    return core_buf_init(&sheet->kept, NULL, 0) && screensheet_read(sheet, text, sheet_max);
}

static bool screenmerge_arrange(const screenmerge_input *input, screenmerge_room *room) {
    const char *compiled = input->page->sheet == NULL ? "" : input->page->sheet;
    screensheet_stand stand = {.blocks = input->table, .page = input->page, .club = &room->club};
    (void)screenmerge_read(&room->compiled, core_str_from_cstr(compiled), SCREENSHEET_TEXT_MOST);
    bool readable = screenmerge_read(&room->club, input->club_sheet, input->sheet_max);
    screensheet_lay(&stand, &room->laid);
    return readable;
}

static bool screenmerge_has_room(const screenmerge_page *page, const screenblock_row *row, uint16_t most) {
    return page->count < SCREENMERGE_BLOCKS && page->count < most && page->reads + row->reads <= SCREENMERGE_READS;
}

static void screenmerge_put(screenmerge_page *page, const screenblock_row *row, const screensheet_name *name, const screenmerge_room *room) {
    core_str_t base = {NULL, 0};
    screenmerge_block *block = &page->blocks[page->count];
    block->row = row;
    block->name = *name;
    block->copy = screenline_copy_of(screensheet_name_text(name), &base);
    screenmerge_settle_block(block, room);
    page->reads = (page->reads + row->reads) & UINT8_MAX;
    page->count++;
}

bool screenmerge_lay(screenmerge_page *page, const screenmerge_input *input, screenmerge_room *room) {
    memset(page, 0, sizeof *page);
    if (!screenmerge_sees(&input->asker, &input->page->need)) return false;
    page->club_unreadable = screenmerge_arrange(input, room) ? 0 : 1;
    page->title = screenmerge_title(input->page, room);
    for (uint8_t index = 0; index < room->laid.shown.count; index++) {
        const screensheet_name *name = &room->laid.shown.names[index];
        const screenblock_row *row = screenmerge_row_seen(input, screensheet_name_text(name));
        if (row == NULL) continue;
        if (screenmerge_has_room(page, row, input->page->most)) {
            screenmerge_put(page, row, name, room);
        } else {
            page->left_out[page->left_out_count] = *name;
            page->left_out_count++;
        }
    }
    return true;
}

bool screenmerge_names(screenmerge_menu *menu, const screenmerge_input *input, screenmerge_room *room) {
    memset(menu, 0, sizeof *menu);
    if (!screenmerge_sees(&input->asker, &input->page->need)) return false;
    (void)screenmerge_arrange(input, room);
    for (uint8_t index = 0; index < room->laid.shown.count; index++) {
        const screensheet_name *name = &room->laid.shown.names[index];
        if (screenmerge_row_seen(input, screensheet_name_text(name)) == NULL) continue;
        menu->names[menu->count] = *name;
        menu->count++;
    }
    return true;
}
