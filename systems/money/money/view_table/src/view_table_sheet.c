#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/money/view_table/src/view_table_part.h"

static void put_cell(rows *builder, const view_table_sheet_read *read, uint32_t offset, uint32_t column) {
    uint32_t line = read->scratch->columns[column];
    const costs_night_row *row = view_table_find_row(&read->scratch->month_work.reckoned, line);
    bool known = row != NULL && row->known;
    bool missing = view_table_cell_missing(read->gaps, offset, line);
    if (known) view_table_put_cents(builder, (uint8_t)(VIEW_TABLE_KEY_COST_1 + column), row->cents);
    view_table_put_switch(builder, (uint8_t)(VIEW_TABLE_KEY_MISSING_1 + column), missing);
}

static void put_night(rows *builder, const view_table_sheet_read *read, int32_t day, const char head_id[VIEW_TABLE_HEAD_ID_BYTES]) {
    const view_table_scratch *scratch = read->scratch;
    char identity[VIEW_TABLE_HEAD_ID_BYTES];
    size_t length = view_table_night_id(day, head_id, identity);
    uint32_t offset = (uint32_t)(day - read->input->first);
    rows_begin(builder, VIEW_TABLE_SHAPE_NIGHTS);
    rows_text(builder, VIEW_TABLE_KEY_ID, (core_str_t){identity, length});
    rows_signed(builder, VIEW_TABLE_KEY_DAY, day);
    view_table_put_events(builder, read->input->venue, day);
    if (scratch->month_work.reckoned.income.state != COSTS_NIGHT_SALES_ABSENT) {
        view_table_put_cents(builder, VIEW_TABLE_KEY_CAME_IN, scratch->month_work.reckoned.income.gross_cents);
    }
    for (uint32_t column = 0; column < scratch->column_count; column++) put_cell(builder, read, offset, column);
}

static bool compute_head_id(const view_table_sheet_read *read, char head_id[VIEW_TABLE_HEAD_ID_BYTES]) {
    view_table_columns cols = {.line = read->scratch->columns, .gaps = read->gaps,
                               .count = read->scratch->column_count, .first = read->input->first};
    return view_table_sheet_head_id(read->input->book, &cols, head_id);
}

static void put_night_at(rows *builder, const view_table_sheet_read *read, uint32_t index, const char head_id[VIEW_TABLE_HEAD_ID_BYTES]) {
    view_table_scratch *scratch = read->scratch;
    int32_t day = scratch->nights[index];
    costs_night_input one = {.book = read->input->book, .venue = read->input->venue, .sales = read->input->sales,
                             .picked = &scratch->month_work.picked, .day = day};
    costs_night_reckon(&one, &scratch->month_work.gathered, &scratch->month_work.reckoned);
    put_night(builder, read, day, head_id);
}

static void fill_nights(rows *builder, const view_table_sheet_read *read) {
    view_table_scratch *scratch = read->scratch;
    char head_id[VIEW_TABLE_HEAD_ID_BYTES];
    uint32_t start = 0u;
    uint32_t page = read->limit > 0u && read->limit < VIEW_TABLE_NIGHTS_PAGE_MAX ? read->limit : VIEW_TABLE_NIGHTS_PAGE_MAX;
    uint32_t end = scratch->night_count;
    if (!compute_head_id(read, head_id)) return;
    if (read->after.len > 0u) {
        start = view_table_find_after(scratch, head_id, read->after);
        if (start == 0u) return;
    }
    if (start > scratch->night_count) start = scratch->night_count;
    if (page < scratch->night_count - start) end = start + page;
    for (uint32_t index = start; index < end; index++) put_night_at(builder, read, index, head_id);
    if (end < scratch->night_count) rows_rest(builder, VIEW_TABLE_SHAPE_NIGHTS, scratch->night_count - end);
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

const char *view_table_sheet_unit(const costs_book *book, const costs_gaps *gaps, uint32_t line) {
    if (gaps != NULL && !view_table_line_priced(gaps, line)) return "money";
    return view_table_unit(book, line);
}

static void put_head_column(rows *builder, const view_table_sheet_read *read, uint32_t column) {
    uint32_t line = read->scratch->columns[column];
    view_table_put_line_name_at(builder, (uint8_t)(VIEW_TABLE_KEY_NAME_1 + column), read->input->book, line);
    view_table_put_words(builder, (uint8_t)(VIEW_TABLE_KEY_UNIT_1 + column), view_table_sheet_unit(read->input->book, read->gaps, line));
    view_table_put_switch(builder, (uint8_t)(VIEW_TABLE_KEY_VAT_KNOWN_1 + column), view_table_line_vat_known(read->gaps, line));
    rows_unsigned(builder, (uint8_t)(VIEW_TABLE_KEY_MISS_1 + column), read->scratch->line_missing[line - 1u]);
}

static void put_head_sug(rows *builder, const view_table_sheet_read *read, uint32_t column) {
    uint32_t line = read->scratch->columns[column];
    uint32_t gap_slot = read->scratch->line_gap[line - 1u];
    if (gap_slot == 0u) return;
    rows_begin(builder, VIEW_TABLE_SHAPE_SUGS);
    view_table_put_prefixed(builder, "col-", column + 1u);
    view_table_put_line_name(builder, read->input->book, line);
    rows_signed(builder, VIEW_TABLE_KEY_MONTH_DAY, read->input->first);
    put_suggestion(builder, &read->gaps->gap[gap_slot - 1u]);
}

static void fill_head(rows *builder, const view_table_sheet_read *read) {
    const view_table_scratch *scratch = read->scratch;
    char head_id[VIEW_TABLE_HEAD_ID_BYTES];
    view_table_columns cols = {.line = scratch->columns, .gaps = read->gaps,
                               .count = scratch->column_count, .first = read->input->first};
    if (scratch->column_count == 0u) return;
    if (!view_table_sheet_head_id(read->input->book, &cols, head_id)) return;
    rows_begin(builder, VIEW_TABLE_SHAPE_HEAD);
    rows_text(builder, VIEW_TABLE_KEY_ID, core_str_from_cstr(head_id));
    rows_signed(builder, VIEW_TABLE_KEY_MONTH_DAY, read->input->first);
    rows_unsigned(builder, VIEW_TABLE_KEY_LEFT_OUT, scratch->left_out_count);
    rows_unsigned(builder, VIEW_TABLE_KEY_MORE_MISS, scratch->more_miss);
    for (uint32_t column = 0u; column < scratch->column_count; column++) put_head_column(builder, read, column);
}

static void fill_sugs(rows *builder, const view_table_sheet_read *read) {
    for (uint32_t column = 0u; column < read->scratch->column_count; column++) put_head_sug(builder, read, column);
}

static bool bill_before(const view_table_sheet_read *read, uint32_t left_index, uint32_t right_index) {
    const costs_night_row *left = &read->month->row[left_index];
    const costs_night_row *right = &read->month->row[right_index];
    bool left_miss = view_table_bill_missing(read->gaps, left->line);
    bool right_miss = view_table_bill_missing(read->gaps, right->line);
    if (left_miss != right_miss) return left_miss;
    return left->line < right->line;
}

static uint32_t sort_bills(const view_table_sheet_read *read, uint32_t order[COSTS_LINES_CAP]) {
    uint32_t count = read->month->n_rows < COSTS_LINES_CAP ? read->month->n_rows : COSTS_LINES_CAP;
    uint32_t lines = view_table_stored_lines(read->input->book);
    uint32_t kept = 0u;
    for (uint32_t index = 0; index < count; index++) {
        const costs_night_row *row = &read->month->row[index];
        if (row->below || row->line == 0 || row->line > lines) continue;
        uint32_t slot = kept++;
        while (slot > 0u && bill_before(read, index, order[slot - 1u])) {
            order[slot] = order[slot - 1u];
            slot--;
        }
        order[slot] = index;
    }
    return kept;
}

static bool bill_estimate_gross(const view_table_sheet_read *read, const costs_night_row *row, int64_t *gross) {
    uint32_t count = read->gaps->count < COSTS_GAPS_MAX ? read->gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0u; index < count; index++) {
        const costs_gap *gap = &read->gaps->gap[index];
        if (gap->kind == COSTS_GAP_BILL && gap->n_lines > 0u && gap->line[0] == row->line && gap->each_cents != 0) {
            *gross = gap->each_cents;
            return true;
        }
    }
    return !__builtin_add_overflow(row->cents, row->vat_cents, gross);
}

static void fill_bills(rows *builder, const view_table_sheet_read *read) {
    uint32_t order[COSTS_LINES_CAP];
    uint32_t kept = sort_bills(read, order);
    for (uint32_t slot = 0; slot < kept; slot++) {
        const costs_night_row *row = &read->month->row[order[slot]];
        int64_t gross = 0;
        rows_begin(builder, VIEW_TABLE_SHAPE_BILLS);
        view_table_put_prefixed(builder, "bill-", row->line);
        view_table_put_line_name(builder, read->input->book, row->line);
        view_table_put_switch(builder, VIEW_TABLE_KEY_KNOWN, row->known);
        if (row->known) {
            view_table_put_cents(builder, VIEW_TABLE_KEY_COST, row->cents);
            if (row->estimated && bill_estimate_gross(read, row, &gross)) view_table_put_cents(builder, VIEW_TABLE_KEY_EACH, gross);
        }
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
    else if (read->part == VIEW_TABLE_PART_SUGS) fill_sugs(builder, read);
    else fill_nights(builder, read);
}

static bool read_sound(const view_table_sheet_read *read) {
    if (read == NULL || read->input == NULL || read->month == NULL || read->gaps == NULL || read->scratch == NULL) return false;
    if (read->input->book == NULL || read->input->venue == NULL || read->input->sales == NULL) return false;
    if (read->input->first < VIEW_TABLE_SHEET_NIGHT_MIN || read->input->first > VIEW_TABLE_SHEET_NIGHT_MAX) return false;
    if (!costs_month_start(read->input->first)) return false;
    return read->part >= VIEW_TABLE_PART_NIGHTS && read->part <= VIEW_TABLE_PART_SUGS;
}

bool view_table_sheet_plan(const view_table_sheet_read *read) {
    if (!read_sound(read)) return false;
    view_table_plan(read);
    return true;
}

uint32_t view_table_sheet_before(const view_table_sheet_read *read, core_str_t after) {
    char head_id[VIEW_TABLE_HEAD_ID_BYTES];
    if (!read_sound(read) || read->part != VIEW_TABLE_PART_NIGHTS || after.len == 0u) return 0u;
    view_table_plan(read);
    if (!compute_head_id(read, head_id)) return 0u;
    return view_table_find_after(read->scratch, head_id, after);
}

bool view_table_sheet_collect(const view_table_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = view_table_fill, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (!read_sound(read) || place == NULL || bytes == NULL) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
