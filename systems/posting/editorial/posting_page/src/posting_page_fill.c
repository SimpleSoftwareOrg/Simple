#include "systems/posting/editorial/posting_page/src/posting_page_internal.h"

static bool posting_page_row_fits(const rows *builder, const posting_columns_waiting *built, uint32_t reserve) {
    rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
    posting_columns_put_waiting(&measure, built);
    if (measure.overflow || reserve > ROWS_TAIL_MAX) return false;
    if (measure.used > ROWS_TAIL_MAX - reserve) return false;
    return builder->used <= ROWS_TAIL_MAX - reserve - measure.used;
}

void posting_page_fill_wait(rows *builder, const void *subject) {
    const posting_page_wait_source *src = subject;
    posting_page_room *room = src->room;
    uint32_t written = 0u;
    for (uint32_t index = 0u; index < src->chosen_count; index++) {
        posting_view_buf text_buf = {.data = room->row_text, .cap = room->row_text_cap, .parts = room->parts};
        posting_columns_waiting built;
        uint32_t reserve = src->total > src->offset + index + 1u ? POSTING_PAGE_REST_BYTES : 0u;
        posting_page_gather_and_build(src, index, &text_buf, &built);
        if (!posting_page_row_fits(builder, &built, reserve)) break;
        posting_columns_put_waiting(builder, &built);
        written += 1u;
    }
    if (src->total > src->offset + written) {
        rows_rest(builder, POSTING_COLUMNS_SHAPE_WAITING, src->total - src->offset - written);
    }
}

static uint32_t posting_page_measure_show(const posting_columns_show *show) {
    rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
    posting_columns_put_show(&measure, show);
    return measure.overflow ? ROWS_TAIL_MAX + 1u : measure.used;
}

void posting_page_fill_show(rows *builder, const void *subject) {
    const posting_page_show_source *src = subject;
    posting_columns_show built;
    if (builder == NULL || src == NULL || src->input == NULL || src->sheet == NULL || src->room == NULL) return;
    posting_page_build_show(src->input, src->sheet, src->room, &built);
    if (posting_page_measure_show(&built) > ROWS_TAIL_MAX) {
        built.text = (core_str_t){NULL, 0u};
        built.unread |= POSTING_COLUMNS_UNREAD_TEXT;
    }
    posting_columns_put_show(builder, &built);
    posting_page_fill_pictures_and_places(builder, src);
}
