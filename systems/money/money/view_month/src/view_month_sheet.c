#include <stdint.h>

#include "systems/money/money/view_month/src/view_month_part.h"

static void view_month_fill(rows *builder, const void *subject) {
    const view_month_sheet_read *read = subject;
    rows_begin(builder, VIEW_MONTH_SHAPE_ROOT);
    view_month_fill_month(builder, read);
    view_month_fill_goods(builder, read->month);
    view_month_fill_unfinished(builder, read->month);
    view_month_fill_sides(builder, read);
    view_month_fill_nights(builder, read);
    view_month_fill_lines(builder, read);
    view_month_fill_below(builder, read);
}

bool view_month_sheet_collect(const view_month_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = view_month_fill, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (read == NULL || read->book == NULL || read->venue == NULL || read->month == NULL) return false;
    if (read->first < VIEW_MONTH_SHEET_NIGHT_MIN || read->first > VIEW_MONTH_SHEET_NIGHT_MAX) return false;
    if (place == NULL || bytes == NULL) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
