#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static void gather_list_row(const posting_page_wait_source *source, uint32_t index, posting_sheets_source *said, posting_columns_waiting *row) {
    if (source->chosen[index].kind == POSTING_PAGE_ROW_LEFT) {
        posting_sheets_gather_left(source, source->chosen[index].slot, said, row);
        return;
    }
    posting_sheets_gather(source, index, said, row);
}

static uint8_t channel_of_row(const posting_page_wait_source *source, uint32_t index, const posting_sheets_viewer *viewer) {
    const posting_order_key *item = &source->chosen[index];
    if (item->kind != POSTING_PAGE_ROW_LEFT) return source->channel_of == NULL ? 0u : source->channel_of(source->ctx, item);
    if (viewer == NULL || viewer->goes.content == NULL || item->slot >= POSTING_CONTENT_POSTS_CAP) return 0u;
    return viewer->goes.content->posts[item->slot].channel;
}

static bool has_many_channels(const posting_page_wait_source *source, const posting_sheets_viewer *viewer) {
    uint8_t first = 0u;
    for (uint32_t index = 0u; index < source->chosen_count; index++) {
        const uint8_t channel = channel_of_row(source, index, viewer);
        if (first != 0u && channel != 0u && channel != first) return true;
        if (first == 0u) first = channel;
    }
    return false;
}

static bool wants_looks(const posting_sheets_source *source, const posting_columns_item *item, posting_sheets_kind kind) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    if (kind != POSTING_SHEETS_PLANNED || item->state == POSTING_COLUMNS_STATE_NOT_SURE) return true;
    return shown_state_unwanted_online(item, &facts);
}

void posting_sheets_fill_list(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer, posting_sheets_kind kind) {
    const uint64_t shown = (uint64_t)source->offset + source->chosen_count;
    const bool many_channels = has_many_channels(source, viewer);
    for (uint32_t index = 0u; index < source->chosen_count; index++) {
        posting_sheets_source said = {.viewer = viewer};
        posting_columns_waiting row;
        gather_list_row(source, index, &said, &row);
        if (kind == POSTING_SHEETS_NOT_SENT) row.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
        posting_sheets_put_row(builder, &(const posting_sheets_line){.row = &row, .source = &said, .many_channels = many_channels,
                                                                     .wants_looks = wants_looks(&said, &row.item, kind)});
    }
    if (source->total > shown) rows_rest(builder, POSTING_SHEETS_SHAPE_POST, source->total - shown);
}
