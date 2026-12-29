#include <stdint.h>
#include <string.h>

#include "lib/view/words/words.h"
#include "systems/money/money/view_month/src/view_month_part.h"

enum { VIEW_MONTH_PAST_END_DAYS = 31 };

static void view_month_put_side(rows *builder, int32_t day, const char *way, const char *side) {
    static const char thing[] = "money_month:";
    char link[sizeof thing + WORDS_MONTH_BYTES];
    size_t length = sizeof thing - 1;
    view_month_line line;
    memcpy(link, thing, length);
    length += words_month_text(day, link + length, WORDS_MONTH_BYTES);
    view_month_open(&line);
    view_month_say(&line, way);
    view_month_say(&line, view_month_month_name(day));
    rows_begin(builder, VIEW_MONTH_SHAPE_SIDE);
    rows_text(builder, VIEW_MONTH_KEY_ID, core_str_from_cstr(side));
    rows_text(builder, VIEW_MONTH_KEY_TO, (core_str_t){link, length});
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

void view_month_fill_sides(rows *builder, const view_month_sheet_read *read) {
    int32_t after = read->first + VIEW_MONTH_PAST_END_DAYS;
    if (read->first > VIEW_MONTH_SHEET_NIGHT_MIN) view_month_put_side(builder, read->first - 1, "Before: ", "before");
    if (read->month->begun && !read->month->open && after <= VIEW_MONTH_SHEET_NIGHT_MAX) view_month_put_side(builder, after, "After: ", "after");
}
