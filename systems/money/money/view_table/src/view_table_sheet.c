#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_table/src/view_table_part.h"

static void put_cell(rows *builder, const view_table_sheet_read *read, uint32_t offset, uint32_t column) {
    uint32_t line = read->scratch->columns[column];
    const costs_night_row *row = view_table_find_row(&read->scratch->month_work.reckoned, line);
    bool known = row != NULL && row->known;
    bool missing = view_table_cell_missing(read->gaps, offset, line);
    uint8_t known_key = 0u;
    uint8_t cost_key = 0u;
    uint8_t missing_key = 0u;
    if (!core_narrow_u8(VIEW_TABLE_KEY_KNOWN_1 + column, &known_key)) return;
    if (!core_narrow_u8(VIEW_TABLE_KEY_COST_1 + column, &cost_key)) return;
    if (!core_narrow_u8(VIEW_TABLE_KEY_MISSING_1 + column, &missing_key)) return;
    view_table_put_switch(builder, known_key, known);
    if (known) view_table_put_cents(builder, cost_key, row->cents);
    view_table_put_switch(builder, missing_key, missing);
}

static void put_night(rows *builder, const view_table_sheet_read *read, int32_t day) {
    const view_table_scratch *scratch = read->scratch;
    char date[WORDS_DATE_BYTES];
    size_t length = words_date_text(day, date, sizeof date);
    uint32_t offset = (uint32_t)(day - read->input->first);
    rows_begin(builder, VIEW_TABLE_SHAPE_ROOT);
    rows_text(builder, VIEW_TABLE_KEY_ID, (core_str_t){date, length});
    rows_signed(builder, VIEW_TABLE_KEY_DAY, day);
    view_table_put_events(builder, read->input->venue, day);
    if (scratch->month_work.reckoned.income.state == COSTS_NIGHT_SALES_KNOWN) {
        view_table_put_cents(builder, VIEW_TABLE_KEY_CAME_IN, scratch->month_work.reckoned.income.net_cents);
    }
    for (uint32_t column = 0; column < scratch->column_count; column++) put_cell(builder, read, offset, column);
}

static void fill_nights(rows *builder, const view_table_sheet_read *read) {
    view_table_scratch *scratch = read->scratch;
    int32_t last = view_table_month_last(read->input->first);
    if (read->input->tonight <= read->input->first) return;
    int32_t upto = read->input->tonight - 1 < last ? read->input->tonight - 1 : last;
    for (int32_t day = read->input->first; day <= upto; day++) {
        costs_night_input one = {.book = read->input->book, .venue = read->input->venue, .sales = read->input->sales,
                                 .picked = &scratch->month_work.picked, .day = day};
        costs_night_reckon(&one, &scratch->month_work.gathered, &scratch->month_work.reckoned);
        if (view_table_took_place(read->input, &scratch->month_work.gathered, day)) put_night(builder, read, day);
    }
}

static void put_suggestion(rows *builder, const costs_gap *gap) {
    size_t length = 0;
    uint32_t count = view_table_gap_nights(gap);
    int64_t together = 0;
    while (length < COSTS_GAP_KEY_BYTES && gap->key[length] != '\0') length++;
    if (length > 0) rows_text(builder, VIEW_TABLE_KEY_GAP, (core_str_t){gap->key, length});
    view_table_put_cents(builder, VIEW_TABLE_KEY_EACH, gap->each_cents);
    if (gap->entries > 0u && !__builtin_mul_overflow(gap->each_cents, (int64_t)gap->entries, &together)) {
        view_table_put_cents(builder, VIEW_TABLE_KEY_TOGETHER, together);
    }
    rows_unsigned(builder, VIEW_TABLE_KEY_GAP_NIGHTS, count);
}

static void fill_head(rows *builder, const view_table_sheet_read *read) {
    const view_table_scratch *scratch = read->scratch;
    for (uint32_t column = 0; column < scratch->column_count; column++) {
        uint32_t line = scratch->columns[column];
        uint32_t gap_slot = scratch->line_gap[line - 1u];
        rows_begin(builder, VIEW_TABLE_SHAPE_ROOT);
        view_table_put_prefixed(builder, "col-", column + 1u);
        rows_unsigned(builder, VIEW_TABLE_KEY_PLACE, column + 1u);
        view_table_put_line_name(builder, read->input->book, line);
        const char *unit = view_table_line_priced(read->gaps, line) ? view_table_unit_word(read->input->book, line) : "money";
        view_table_put_words(builder, VIEW_TABLE_KEY_UNIT, unit);
        rows_unsigned(builder, VIEW_TABLE_KEY_MISSING_COUNT, scratch->line_missing[line - 1u]);
        rows_unsigned(builder, VIEW_TABLE_KEY_LEFT_OUT, scratch->left_out_count);
        if (gap_slot > 0u) put_suggestion(builder, &read->gaps->gap[gap_slot - 1u]);
        view_table_put_switch(builder, VIEW_TABLE_KEY_VAT_KNOWN, view_table_line_vat_known(read->gaps, line));
    }
}

static void fill_bills(rows *builder, const view_table_sheet_read *read) {
    uint32_t count = read->month->n_rows < COSTS_LINES_CAP ? read->month->n_rows : COSTS_LINES_CAP;
    uint32_t lines = view_table_stored_lines(read->input->book);
    for (uint32_t index = 0; index < count; index++) {
        const costs_night_row *row = &read->month->row[index];
        if (row->below || row->line == 0 || row->line > lines) continue;
        rows_begin(builder, VIEW_TABLE_SHAPE_ROOT);
        view_table_put_prefixed(builder, "bill-", row->line);
        view_table_put_line_name(builder, read->input->book, row->line);
        view_table_put_switch(builder, VIEW_TABLE_KEY_KNOWN, row->known);
        if (row->known) view_table_put_cents(builder, VIEW_TABLE_KEY_COST, row->cents);
        view_table_put_switch(builder, VIEW_TABLE_KEY_MISSING, view_table_bill_missing(read->gaps, row->line));
        view_table_put_switch(builder, VIEW_TABLE_KEY_ESTIMATED, row->estimated);
        view_table_put_switch(builder, VIEW_TABLE_KEY_VAT_KNOWN, view_table_bill_vat_known(read, row->line));
    }
}

static void view_table_fill(rows *builder, const void *subject) {
    const view_table_sheet_read *read = subject;
    if (read->part == VIEW_TABLE_PART_BILLS) {
        fill_bills(builder, read);
        return;
    }
    view_table_plan(read);
    if (read->part == VIEW_TABLE_PART_HEAD) fill_head(builder, read);
    else fill_nights(builder, read);
}

static bool pointers_sound(const view_table_sheet_read *read) {
    if (read == NULL || read->input == NULL || read->month == NULL || read->gaps == NULL || read->scratch == NULL) return false;
    return read->input->book != NULL && read->input->venue != NULL && read->input->sales != NULL;
}

static bool read_sound(const view_table_sheet_read *read) {
    if (!pointers_sound(read)) return false;
    if (read->input->first < VIEW_TABLE_SHEET_NIGHT_MIN || read->input->first > VIEW_TABLE_SHEET_NIGHT_MAX) return false;
    if (!costs_month_start(read->input->first)) return false;
    return read->part >= VIEW_TABLE_PART_NIGHTS && read->part <= VIEW_TABLE_PART_BILLS;
}

bool view_table_sheet_collect(const view_table_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = view_table_fill, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (!read_sound(read) || place == NULL || bytes == NULL) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
