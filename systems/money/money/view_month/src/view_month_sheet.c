#include <stdint.h>

#include "systems/money/money/view_month/src/view_month_part.h"

static const rows_field view_month_columns[] = {
    {.name = "id", .shape = VIEW_MONTH_SHAPE_ROOT, .key = VIEW_MONTH_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_PAY, .label = "Month"},
    {.name = "month_words", .shape = VIEW_MONTH_SHAPE_ROOT, .key = VIEW_MONTH_KEY_MONTH_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Month"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_GOOD, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Result"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_GOOD, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_LEAD, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Result"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_LEAD, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_WAIT, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Wait"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_ROW, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Part"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_LAST, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Result"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_LAST, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_NOTE, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Note"},
    {.name = "id", .shape = VIEW_MONTH_SHAPE_NIGHT, .key = VIEW_MONTH_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_PAY, .label = "Night"},
    {.name = "day", .shape = VIEW_MONTH_SHAPE_NIGHT, .key = VIEW_MONTH_KEY_DAY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Day"},
    {.name = "event", .shape = VIEW_MONTH_SHAPE_NIGHT, .key = VIEW_MONTH_KEY_EVENT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Event"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_OPEN, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Open"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_LINE, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Cost"},
    {.name = "how", .shape = VIEW_MONTH_SHAPE_LINE, .key = VIEW_MONTH_KEY_HOW,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "How"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_LINE, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_TOTAL, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Sum"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_TOTAL, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_BELOW, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Cost"},
    {.name = "how", .shape = VIEW_MONTH_SHAPE_BELOW, .key = VIEW_MONTH_KEY_HOW,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "How"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_BELOW, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "id", .shape = VIEW_MONTH_SHAPE_SIDE, .key = VIEW_MONTH_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_PAY, .label = "Side"},
    {.name = "to", .shape = VIEW_MONTH_SHAPE_SIDE, .key = VIEW_MONTH_KEY_TO,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Month", .thing = "money_month"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_SIDE, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Way"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_WARN, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Warning"},
    {.name = "to", .shape = VIEW_MONTH_SHAPE_NIGHT, .key = VIEW_MONTH_KEY_TO,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Open", .thing = "money_night"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_COSTS, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Costs"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_EXTRA, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Apart"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_NONE, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "None"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_SHORT, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Not complete"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_MISSING, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Cost"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_MISSING, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "how", .shape = VIEW_MONTH_SHAPE_MISSING, .key = VIEW_MONTH_KEY_HOW,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "How"},
    {.name = "name", .shape = VIEW_MONTH_SHAPE_APART, .key = VIEW_MONTH_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Cost"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_APART, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "how", .shape = VIEW_MONTH_SHAPE_APART, .key = VIEW_MONTH_KEY_HOW,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "How"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_ABOUT, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_ROW, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_SAID, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "amount", .shape = VIEW_MONTH_SHAPE_NIGHT, .key = VIEW_MONTH_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_GAP, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Goods"},
    {.name = "text", .shape = VIEW_MONTH_SHAPE_UNDER, .key = VIEW_MONTH_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Under"},
};

static const rows_list view_month_lists[] = {
    {.name = "sides", .shape = VIEW_MONTH_SHAPE_SIDE, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "good", .shape = VIEW_MONTH_SHAPE_GOOD, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "lead", .shape = VIEW_MONTH_SHAPE_LEAD, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "wait", .shape = VIEW_MONTH_SHAPE_WAIT, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "rows", .shape = VIEW_MONTH_SHAPE_ROW, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "about", .shape = VIEW_MONTH_SHAPE_ABOUT, .parent = VIEW_MONTH_SHAPE_ROW},
    {.name = "warn", .shape = VIEW_MONTH_SHAPE_WARN, .parent = VIEW_MONTH_SHAPE_ROW},
    {.name = "last", .shape = VIEW_MONTH_SHAPE_LAST, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "notes", .shape = VIEW_MONTH_SHAPE_NOTE, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "none", .shape = VIEW_MONTH_SHAPE_NONE, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "nights", .shape = VIEW_MONTH_SHAPE_NIGHT, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "about", .shape = VIEW_MONTH_SHAPE_SAID, .parent = VIEW_MONTH_SHAPE_NIGHT},
    {.name = "open", .shape = VIEW_MONTH_SHAPE_OPEN, .parent = VIEW_MONTH_SHAPE_NIGHT},
    {.name = "costs", .shape = VIEW_MONTH_SHAPE_COSTS, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "lines", .shape = VIEW_MONTH_SHAPE_LINE, .parent = VIEW_MONTH_SHAPE_COSTS},
    {.name = "total", .shape = VIEW_MONTH_SHAPE_TOTAL, .parent = VIEW_MONTH_SHAPE_COSTS},
    {.name = "extra", .shape = VIEW_MONTH_SHAPE_EXTRA, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "below", .shape = VIEW_MONTH_SHAPE_BELOW, .parent = VIEW_MONTH_SHAPE_EXTRA},
    {.name = "short", .shape = VIEW_MONTH_SHAPE_SHORT, .parent = VIEW_MONTH_SHAPE_ROOT},
    {.name = "missing", .shape = VIEW_MONTH_SHAPE_MISSING, .parent = VIEW_MONTH_SHAPE_COSTS},
    {.name = "apart", .shape = VIEW_MONTH_SHAPE_APART, .parent = VIEW_MONTH_SHAPE_EXTRA},
    {.name = "gap", .shape = VIEW_MONTH_SHAPE_GAP, .parent = VIEW_MONTH_SHAPE_ROW},
    {.name = "under", .shape = VIEW_MONTH_SHAPE_UNDER, .parent = VIEW_MONTH_SHAPE_ROOT},
};

const rows_table view_month_sheet_table = {
    .columns = view_month_columns,
    .lists = view_month_lists,
    .shape = VIEW_MONTH_SHAPE_ROOT,
    .column_count = sizeof view_month_columns / sizeof view_month_columns[0],
    .list_count = sizeof view_month_lists / sizeof view_month_lists[0],
};

static void view_month_fill(rows *builder, const void *subject) {
    const view_month_sheet_read *read = subject;
    rows_begin(builder, VIEW_MONTH_SHAPE_ROOT);
    view_month_fill_month(builder, read->first);
    view_month_fill_sides(builder, read);
    view_month_fill_leading(builder, read);
    view_month_fill_rows(builder, read);
    view_month_fill_last(builder, read);
    view_month_fill_notes(builder, read);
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
