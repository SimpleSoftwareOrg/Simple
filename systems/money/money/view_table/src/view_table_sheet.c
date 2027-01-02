#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_table/src/view_table_part.h"

static bool column_key(uint32_t base, uint32_t column, uint8_t *out) {
    return core_narrow_u8((uint64_t)base + column, out);
}

static void put_cell(rows *builder, const view_table_sheet_read *read, uint32_t offset, uint32_t column) {
    uint32_t line = read->scratch->columns[column];
    const costs_night_row *row = view_table_find_row(&read->scratch->month_work.reckoned, line);
    bool known = row != NULL && row->known;
    bool missing = view_table_cell_missing(read->gaps, offset, line);
    uint8_t cost_key = 0u;
    uint8_t missing_key = 0u;
    if (!column_key(VIEW_TABLE_KEY_COST_1, column, &cost_key) ||
        !column_key(VIEW_TABLE_KEY_MISSING_1, column, &missing_key)) return;
    if (known) view_table_put_cents(builder, cost_key, row->cents);
    view_table_put_switch(builder, missing_key, missing);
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

static const char *suggestion_per_word(const costs_book *book, const costs_gap *gap) {
    uint32_t line = gap->n_lines > 0u ? gap->line[0] : 0u;
    if (line > 0u && line <= view_table_stored_lines(book) && book->line[line - 1u].how == MONEY_COSTS_PER_PERSON_EVENT) {
        return "event";
    }
    return "night";
}

static void put_suggestion(rows *builder, const costs_book *book, const costs_gap *gap) {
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
    view_table_put_words(builder, VIEW_TABLE_KEY_PER, suggestion_per_word(book, gap));
    rows_unsigned(builder, VIEW_TABLE_KEY_ENTRIES, gap->entries);
}

const char *view_table_sheet_unit(const costs_book *book, const costs_gaps *gaps, uint32_t line) {
    if (gaps != NULL && !view_table_line_priced(gaps, line)) return "money";
    return view_table_unit(book, line);
}

static void put_head_column(rows *builder, const view_table_sheet_read *read, uint32_t column) {
    uint32_t line = read->scratch->columns[column];
    uint8_t name_key = 0u;
    uint8_t unit_key = 0u;
    uint8_t vat_key = 0u;
    uint8_t miss_key = 0u;
    if (!column_key(VIEW_TABLE_KEY_NAME_1, column, &name_key) || !column_key(VIEW_TABLE_KEY_UNIT_1, column, &unit_key) ||
        !column_key(VIEW_TABLE_KEY_VAT_KNOWN_1, column, &vat_key) || !column_key(VIEW_TABLE_KEY_MISS_1, column, &miss_key)) return;
    view_table_put_line_name_at(builder, name_key, read->input->book, line);
    view_table_put_words(builder, unit_key, view_table_sheet_unit(read->input->book, read->gaps, line));
    view_table_put_switch(builder, vat_key, view_table_line_vat_known(read->gaps, line));
    rows_unsigned(builder, miss_key, read->scratch->line_missing[line - 1u]);
}

static void put_one_sug(rows *builder, const view_table_sheet_read *read, uint32_t line, const costs_gap *gap) {
    size_t length = 0u;
    while (length < COSTS_GAP_KEY_BYTES && gap->key[length] != '\0') length++;
    rows_begin(builder, VIEW_TABLE_SHAPE_SUGS);
    if (length > 0u) rows_text(builder, VIEW_TABLE_KEY_ID, (core_str_t){gap->key, length});
    view_table_put_line_name(builder, read->input->book, line);
    rows_signed(builder, VIEW_TABLE_KEY_MONTH_DAY, read->input->first);
    put_suggestion(builder, read->input->book, gap);
}

static void put_col_sugs(rows *builder, const view_table_sheet_read *read, uint32_t column, uint32_t *emitted) {
    uint32_t line = read->scratch->columns[column];
    uint32_t count = read->gaps->count < COSTS_GAPS_MAX ? read->gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0u; index < count && *emitted < VIEW_TABLE_SUGS_MAX; index++) {
        const costs_gap *gap = &read->gaps->gap[index];
        if (gap->kind != COSTS_GAP_LINE || !gap->suggested || gap->n_lines == 0u || gap->line[0] != line) continue;
        put_one_sug(builder, read, line, gap);
        (*emitted)++;
    }
}

static uint32_t more_miss_after(const view_table_sheet_read *read, const char head_id[VIEW_TABLE_HEAD_ID_BYTES]) {
    const view_table_scratch *scratch = read->scratch;
    uint32_t start = 0u;
    uint32_t page = read->limit > 0u && read->limit < VIEW_TABLE_NIGHTS_PAGE_MAX ? read->limit : VIEW_TABLE_NIGHTS_PAGE_MAX;
    uint32_t end = scratch->night_count;
    uint32_t missing = 0u;
    if (read->after.len > 0u) {
        start = view_table_find_after(scratch, head_id, read->after);
        if (start == 0u) return 0u;
    }
    if (start > scratch->night_count) start = scratch->night_count;
    if (page < scratch->night_count - start) end = start + page;
    for (uint32_t index = end; index < scratch->night_count; index++) {
        uint32_t offset = (uint32_t)(scratch->nights[index] - read->input->first);
        if (view_table_day_has_gap(read->gaps, offset)) missing++;
    }
    return missing;
}

static void fill_head(rows *builder, const view_table_sheet_read *read) {
    const view_table_scratch *scratch = read->scratch;
    char head_id[VIEW_TABLE_HEAD_ID_BYTES];
    view_table_columns cols = {.line = scratch->columns, .gaps = read->gaps,
                               .count = scratch->column_count, .first = read->input->first};
    if (!view_table_sheet_head_id(read->input->book, &cols, head_id)) return;
    rows_begin(builder, VIEW_TABLE_SHAPE_HEAD);
    rows_text(builder, VIEW_TABLE_KEY_ID, core_str_from_cstr(head_id));
    rows_signed(builder, VIEW_TABLE_KEY_MONTH_DAY, read->input->first);
    rows_unsigned(builder, VIEW_TABLE_KEY_LEFT_OUT, scratch->left_out_count);
    rows_unsigned(builder, VIEW_TABLE_KEY_MORE_MISS, more_miss_after(read, head_id));
    rows_unsigned(builder, VIEW_TABLE_KEY_MORE_BILLS, scratch->more_bills);
    for (uint32_t column = 0u; column < scratch->column_count; column++) put_head_column(builder, read, column);
}

static void fill_sugs(rows *builder, const view_table_sheet_read *read) {
    uint32_t emitted = 0u;
    for (uint32_t column = 0u; column < read->scratch->column_count && emitted < VIEW_TABLE_SUGS_MAX; column++) {
        put_col_sugs(builder, read, column, &emitted);
    }
}

static bool bill_line_before(const costs_gaps *gaps, uint32_t left_line, uint32_t right_line) {
    bool left_miss = view_table_bill_missing(gaps, left_line);
    bool right_miss = view_table_bill_missing(gaps, right_line);
    if (left_miss != right_miss) return left_miss;
    return left_line < right_line;
}

static void insert_bill_line(const costs_gaps *gaps, uint32_t order[COSTS_LINES_CAP], uint32_t *kept, uint32_t line) {
    uint32_t slot = *kept;
    (*kept)++;
    while (slot > 0u && bill_line_before(gaps, line, order[slot - 1u])) {
        order[slot] = order[slot - 1u];
        slot--;
    }
    order[slot] = line;
}

static const costs_night_row *find_month_bill_row(const costs_month *month, uint32_t line) {
    uint32_t count = month->n_rows < COSTS_LINES_CAP ? month->n_rows : COSTS_LINES_CAP;
    for (uint32_t index = 0u; index < count; index++) {
        if (!month->row[index].below && month->row[index].line == line) return &month->row[index];
    }
    return NULL;
}

static uint32_t collect_bill_lines(const view_table_sheet_read *read, uint32_t order[COSTS_LINES_CAP]) {
    uint32_t count = read->month->n_rows < COSTS_LINES_CAP ? read->month->n_rows : COSTS_LINES_CAP;
    uint32_t lines = view_table_stored_lines(read->input->book);
    uint8_t seen[COSTS_LINES_CAP] = {0};
    uint32_t kept = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        const costs_night_row *row = &read->month->row[index];
        if (row->below || row->line == 0u || row->line > lines || seen[row->line - 1u] != 0u) continue;
        seen[row->line - 1u] = 1u;
        insert_bill_line(read->gaps, order, &kept, row->line);
    }
    for (uint32_t line = 1u; line <= lines; line++) {
        if (seen[line - 1u] == 0u && view_table_bill_missing(read->gaps, line)) {
            insert_bill_line(read->gaps, order, &kept, line);
        }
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

static void put_one_bill(rows *builder, const view_table_sheet_read *read, uint32_t line) {
    const costs_night_row *row = find_month_bill_row(read->month, line);
    bool known = row != NULL && row->known;
    bool estimated = row != NULL && row->estimated;
    int64_t gross = 0;
    rows_begin(builder, VIEW_TABLE_SHAPE_BILLS);
    view_table_put_prefixed(builder, "bill-", line);
    view_table_put_line_name(builder, read->input->book, line);
    view_table_put_switch(builder, VIEW_TABLE_KEY_KNOWN, known);
    if (known) {
        view_table_put_cents(builder, VIEW_TABLE_KEY_COST, row->cents);
        if (estimated && bill_estimate_gross(read, row, &gross)) view_table_put_cents(builder, VIEW_TABLE_KEY_EACH, gross);
    }
    view_table_put_switch(builder, VIEW_TABLE_KEY_MISSING, view_table_bill_missing(read->gaps, line));
    view_table_put_switch(builder, VIEW_TABLE_KEY_ESTIMATED, estimated);
    view_table_put_switch(builder, VIEW_TABLE_KEY_VAT_KNOWN, view_table_bill_vat_known(read, line));
}

static void fill_bills(rows *builder, const view_table_sheet_read *read) {
    uint32_t order[COSTS_LINES_CAP];
    uint32_t kept = collect_bill_lines(read, order);
    uint32_t shown = kept < VIEW_TABLE_BILLS_PAGE_MAX ? kept : VIEW_TABLE_BILLS_PAGE_MAX;
    for (uint32_t slot = 0u; slot < shown; slot++) put_one_bill(builder, read, order[slot]);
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

static bool read_has_objects(const view_table_sheet_read *read) {
    if (read == NULL || read->input == NULL || read->month == NULL) return false;
    return read->gaps != NULL && read->scratch != NULL;
}

static bool read_sound(const view_table_sheet_read *read) {
    if (!read_has_objects(read)) return false;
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
