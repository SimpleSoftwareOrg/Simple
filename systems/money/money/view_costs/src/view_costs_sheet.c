#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/money/view_costs/src/view_costs_part.h"

static const rows_field night_columns[] = {
    {.name = "id", .shape = VIEW_COSTS_ROW_NIGHT, .key = VIEW_COSTS_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_PAY, .label = "Night"},
    {.name = "day_words", .shape = VIEW_COSTS_ROW_NIGHT, .key = VIEW_COSTS_KEY_DAY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Day"},
    {.name = "amount", .shape = VIEW_COSTS_ROW_GOOD, .key = VIEW_COSTS_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Left"},
    {.name = "text", .shape = VIEW_COSTS_ROW_GOOD, .key = VIEW_COSTS_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "amount", .shape = VIEW_COSTS_ROW_LEAD, .key = VIEW_COSTS_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Figure"},
    {.name = "text", .shape = VIEW_COSTS_ROW_LEAD, .key = VIEW_COSTS_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "text", .shape = VIEW_COSTS_ROW_WAIT, .key = VIEW_COSTS_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Missing"},
    {.name = "name", .shape = VIEW_COSTS_ROW_SUM, .key = VIEW_COSTS_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Part"},
    {.name = "about", .shape = VIEW_COSTS_ROW_SUM, .key = VIEW_COSTS_KEY_ABOUT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "amount", .shape = VIEW_COSTS_ROW_SUM, .key = VIEW_COSTS_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "name", .shape = VIEW_COSTS_ROW_LAST, .key = VIEW_COSTS_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Result"},
    {.name = "amount", .shape = VIEW_COSTS_ROW_LAST, .key = VIEW_COSTS_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "text", .shape = VIEW_COSTS_ROW_NOTE, .key = VIEW_COSTS_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Note"},
    {.name = "head", .shape = VIEW_COSTS_ROW_MISSING, .key = VIEW_COSTS_KEY_HEAD,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Missing"},
    {.name = "name", .shape = VIEW_COSTS_ROW_GAP, .key = VIEW_COSTS_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Cost"},
    {.name = "about", .shape = VIEW_COSTS_ROW_GAP, .key = VIEW_COSTS_KEY_ABOUT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "why", .shape = VIEW_COSTS_ROW_GAP, .key = VIEW_COSTS_KEY_WHY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Why"},
    {.name = "name", .shape = VIEW_COSTS_ROW_LINE, .key = VIEW_COSTS_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Cost"},
    {.name = "how", .shape = VIEW_COSTS_ROW_LINE, .key = VIEW_COSTS_KEY_HOW,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "From"},
    {.name = "amount", .shape = VIEW_COSTS_ROW_LINE, .key = VIEW_COSTS_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "name", .shape = VIEW_COSTS_ROW_TOTAL, .key = VIEW_COSTS_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Sum"},
    {.name = "amount", .shape = VIEW_COSTS_ROW_TOTAL, .key = VIEW_COSTS_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
};

static const rows_list night_lists[] = {
    {.name = "good", .shape = VIEW_COSTS_ROW_GOOD, .parent = VIEW_COSTS_ROW_NIGHT},
    {.name = "lead", .shape = VIEW_COSTS_ROW_LEAD, .parent = VIEW_COSTS_ROW_NIGHT},
    {.name = "wait", .shape = VIEW_COSTS_ROW_WAIT, .parent = VIEW_COSTS_ROW_NIGHT},
    {.name = "rows", .shape = VIEW_COSTS_ROW_SUM, .parent = VIEW_COSTS_ROW_NIGHT},
    {.name = "last", .shape = VIEW_COSTS_ROW_LAST, .parent = VIEW_COSTS_ROW_NIGHT},
    {.name = "notes", .shape = VIEW_COSTS_ROW_NOTE, .parent = VIEW_COSTS_ROW_NIGHT},
    {.name = "missing", .shape = VIEW_COSTS_ROW_MISSING, .parent = VIEW_COSTS_ROW_NIGHT},
    {.name = "gaps", .shape = VIEW_COSTS_ROW_GAP, .parent = VIEW_COSTS_ROW_MISSING},
    {.name = "lines", .shape = VIEW_COSTS_ROW_LINE, .parent = VIEW_COSTS_ROW_NIGHT},
    {.name = "total", .shape = VIEW_COSTS_ROW_TOTAL, .parent = VIEW_COSTS_ROW_NIGHT},
};

const rows_table view_costs_sheet_night_table = {
    .columns = night_columns,
    .lists = night_lists,
    .shape = VIEW_COSTS_ROW_NIGHT,
    .column_count = sizeof night_columns / sizeof night_columns[0],
    .list_count = sizeof night_lists / sizeof night_lists[0],
};

static void fill_night(rows *builder, const void *subject) {
    const view_costs_sheet_read *read = subject;
    char date[WORDS_DATE_BYTES];
    char day[WORDS_DAY_BYTES];
    rows_begin(builder, VIEW_COSTS_ROW_NIGHT);
    rows_text(builder, VIEW_COSTS_KEY_ID, (core_str_t){date, words_date_text(read->night, date, sizeof date)});
    rows_text(builder, VIEW_COSTS_KEY_DAY, (core_str_t){day, words_day_text(read->night, day, sizeof day)});
    view_costs_fill_left(builder, read);
    view_costs_fill_missing(builder, read);
    view_costs_fill_lines(builder, read);
}

static bool sheet_reckoned(const view_costs_sheet_read *read) {
    if (read == NULL || read->book == NULL || read->venue == NULL || read->sales == NULL || read->scratch == NULL ||
        read->night < VIEW_COSTS_SHEET_NIGHT_MIN || read->night > VIEW_COSTS_SHEET_NIGHT_MAX) return false;
    costs_night_input input = {.book = read->book, .venue = read->venue, .sales = read->sales,
                               .picked = &read->scratch->picked, .day = read->night};
    costs_night_pick(read->book, read->night, &read->scratch->picked);
    costs_night_reckon(&input, &read->scratch->gathered, &read->scratch->reckoned);
    return true;
}

static bool said_for_the_night(const costs_night_row *row) {
    return row->from == COSTS_FROM_BILL || row->from == COSTS_FROM_ENTRY || row->from == COSTS_FROM_SHIFTS || row->from == COSTS_NIGHT_FROM_SEVERAL;
}

bool view_costs_sheet_known(const view_costs_sheet_read *read) {
    if (!sheet_reckoned(read)) return false;
    const costs_night *night = &read->scratch->reckoned;
    if (night->n_rows == 0) return false;
    if (night->n_loose > 0) return true;
    for (uint32_t index = 0; index < night->n_rows; index++) {
        if (said_for_the_night(&night->row[index])) return true;
    }
    return false;
}

bool view_costs_sheet_night_collect(const view_costs_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = fill_night, .subject = read};
    if (bytes != NULL) *bytes = 0;
    return sheet_reckoned(read) && rows_collect(&reply, place, capacity, bytes);
}
