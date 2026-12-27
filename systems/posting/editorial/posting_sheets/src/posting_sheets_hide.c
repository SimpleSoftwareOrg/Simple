#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static void hide(core_str_t *cell) {
    if (cell->ptr != NULL && cell->len > 0u) *cell = core_str_from_cstr("Refused by the channel. Ask Claude what the channel answered.");
}

static bool was_refused(const posting_columns_item *item, const posting_sheets_viewer *viewer) {
    if (viewer == NULL || viewer->is_refused == NULL || item->has_post_id == 0u) return false;
    return item->state == POSTING_COLUMNS_STATE_NOT_SENT && viewer->is_refused(viewer->context, item->post_id);
}

static bool tells_why(const posting_columns_note *note) {
    static const char *const ids[] = {"not_sent", "refused", "other"};
    for (size_t index = 0u; index < sizeof ids / sizeof *ids; index++) {
        if (core_str_starts_with(note->note_id, core_str_from_cstr(ids[index]))) return true;
    }
    return false;
}

void posting_sheets_hide_row(posting_columns_item *item, const posting_sheets_viewer *viewer) {
    if (was_refused(item, viewer)) hide(&item->needs);
}

static void hide_places(posting_page_show_work *work, uint32_t count, const posting_sheets_viewer *viewer) {
    if (viewer == NULL || viewer->is_refused == NULL) return;
    for (uint32_t index = 0u; index < count; index++) {
        posting_columns_place *place = &work->places[index];
        if (place->has_item_id != 0u && viewer->is_refused(viewer->context, place->item_id)) hide(&place->says);
    }
}

void posting_sheets_hide_post(posting_page_show_work *work, const posting_page_fill_plan *plan, const posting_sheets_viewer *viewer) {
    hide_places(work, plan->places_fit, viewer);
    if (!was_refused(&work->show.item, viewer)) return;
    hide(&work->show.item.needs);
    hide(&work->show.state_says);
    for (uint32_t index = 0u; index < plan->notes_fit; index++) {
        if (tells_why(&work->notes[index])) hide(&work->notes[index].text);
    }
}
