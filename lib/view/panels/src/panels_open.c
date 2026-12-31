#include "lib/view/panels/src/panels_internal.h"

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"

enum { CLOSE_LINE_BYTES = 40 };

static uint32_t find_in(const panels_row *rows, uint32_t row_count, core_str_t name) {
    uint32_t row = 0;
    while (row < row_count && !core_str_eq(core_str_from_cstr(rows[row].name), name)) row++;
    return row;
}

static uint32_t find_row(const panels_page *page, const char *name) {
    return find_in(page->rows, page->row_count, core_str_from_cstr(name));
}

bool panels_can_take(const panels_row *rows, uint32_t row_count, core_str_t change) {
    core_str_t verb;
    core_str_t name;
    core_str_t rest;
    core_str_halve(change, core_str_from_cstr(" "), &verb, &rest);
    if (!core_str_eq(verb, core_str_from_cstr("add"))) return true;
    core_str_halve(rest, core_str_from_cstr(" "), &name, &rest);
    return find_in(rows, row_count, name) < row_count;
}

static bool leave_out(panels_room *room, const char *name) {
    char bytes[CLOSE_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return false;
    core_buf_put_str(&line, core_str_from_cstr("close "));
    core_buf_put_str(&line, core_str_from_cstr(name));
    return layout_change(&room->tree, core_buf_str(&line), &room->spare) == LAYOUT_OK;
}

static bool read_ready(const panels_page *page, core_str_t text) {
    panels_room *room = page->room;
    if (layout_read(&room->tree, text) != LAYOUT_OK) return false;
    for (uint32_t panel = room->tree.panel_count; panel > 0; panel--) {
        const char *name = room->tree.panels[panel - 1].name;
        if (find_row(page, name) == page->row_count && !leave_out(room, name)) return false;
    }
    return true;
}

bool panels_has(const panels_known *known, uint32_t row) {
    for (uint32_t index = 0; index < known->count; index++) {
        if (known->rows[index] == row) return true;
    }
    return false;
}

bool panels_open(const panels_page *page) {
    panels_room *room = page->room;
    core_buf_t text;
    if (!read_ready(page, page->layout) && !read_ready(page, page->standard)) return false;
    room->open = (panels_known){.count = room->tree.panel_count};
    for (uint32_t panel = 0; panel < room->tree.panel_count; panel++) {
        if (!core_narrow_u8(find_row(page, room->tree.panels[panel].name), &room->open.rows[panel])) return false;
    }
    return core_buf_init(&text, room->text, sizeof room->text) && layout_write(&room->tree, &text);
}

bool panels_learn(panels_room *room) {
    for (uint32_t index = 0; index < room->open.count; index++) {
        uint8_t row = room->open.rows[index];
        if (panels_has(&room->known, row)) continue;
        if (room->known.count == PANELS_TABS_MAX) return false;
        room->known.rows[room->known.count] = row;
        room->known.count++;
    }
    return true;
}
