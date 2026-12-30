#include "lib/view/panels/src/panels_internal.h"

static bool is_sound(const panels_page *page) {
    if (page->row_count > PANELS_ROWS_MAX || page->known.count > PANELS_TABS_MAX) return false;
    for (uint32_t index = 0; index < page->known.count; index++) {
        if (page->known.rows[index] >= page->row_count) return false;
    }
    return true;
}

static a2ui_view_rc_t draw(panels_work *work) {
    panels_room *room = work->room;
    a2ui_view_rc_t fault = A2UI_VIEW_OK;
    room->known = work->page->known;
    work->crowded = !panels_learn(room);
    if (!work->crowded) fault = panels_draw_page(work);
    if (!work->crowded || (fault == A2UI_VIEW_OK && room->known.count == room->open.count)) return fault;
    room->known = (panels_known){0};
    return panels_learn(room) ? panels_draw_page(work) : A2UI_VIEW_BAD_ARG;
}

a2ui_view_rc_t panels_render(const panels_page *page, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch) {
    panels_work work = {.page = page, .room = page->room, .out = out, .scratch = scratch};
    a2ui_view_rc_t fault = is_sound(page) && panels_open(page) ? draw(&work) : A2UI_VIEW_BAD_ARG;
    if (fault != A2UI_VIEW_OK) a2ui_view_reset(out);
    return fault;
}
