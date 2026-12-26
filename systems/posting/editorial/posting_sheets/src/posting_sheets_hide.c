#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static void hide(core_str_t *cell, const posting_columns_item *item, const posting_sheets_viewer *viewer) {
    if (cell->ptr == NULL || cell->len == 0u || !viewer->is_answer(viewer->context, item->post_id, *cell)) return;
    *cell = core_str_from_cstr("Refused by the channel. Ask Claude what the channel answered.");
}

static bool can_ask(const posting_columns_item *item, const posting_sheets_viewer *viewer) {
    return viewer != NULL && viewer->is_answer != NULL && item->has_post_id != 0u;
}

void posting_sheets_hide_row(posting_columns_item *item, const posting_sheets_viewer *viewer) {
    if (!can_ask(item, viewer)) return;
    hide(&item->needs, item, viewer);
    hide(&item->step, item, viewer);
}

void posting_sheets_hide_post(posting_page_show_work *work, const posting_page_fill_plan *plan, const posting_sheets_viewer *viewer) {
    const posting_columns_item *item = &work->show.item;
    if (!can_ask(item, viewer)) return;
    posting_sheets_hide_row(&work->show.item, viewer);
    hide(&work->show.state_says, item, viewer);
    for (uint32_t index = 0u; index < plan->places_fit; index++) hide(&work->places[index].says, item, viewer);
    for (uint32_t index = 0u; index < plan->notes_fit; index++) hide(&work->notes[index].text, item, viewer);
}
