#include <stdint.h>
#include <string.h>

#include "lib/view/words/words.h"
#include "systems/money/money/view_table/src/view_table_part.h"

uint32_t view_table_stored_lines(const costs_book *book) {
    return book->n_lines < COSTS_LINES_CAP ? book->n_lines : COSTS_LINES_CAP;
}

int32_t view_table_month_last(int32_t first) {
    int32_t next = first + VIEW_TABLE_SHORTEST_MONTH;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    return next - 1;
}

static bool night_sold(const costs_month_input *input, int32_t day) {
    const money_sales_shared_night *sales = money_sales_shared_night_of(input->sales, day);
    return sales != NULL && sales->source != MONEY_SOURCE_NONE;
}

bool view_table_took_place(const costs_month_input *input, const costs_night_scratch *gathered, int32_t day) {
    if (gathered->n_live != 0) return true;
    return gathered->n_events == 0 && night_sold(input, day);
}

const costs_night_row *view_table_find_row(const costs_night *night, uint32_t line) {
    for (uint32_t index = 0; index < night->n_rows && index < COSTS_LINES_CAP; index++) {
        if (night->row[index].line == line) return &night->row[index];
    }
    return NULL;
}

static bool gap_has_line(const costs_gap *gap, uint32_t line) {
    uint32_t limit = gap->n_lines < COSTS_GAP_LINES_MAX ? gap->n_lines : COSTS_GAP_LINES_MAX;
    for (uint32_t slot = 0; slot < limit; slot++) {
        if (gap->line[slot] == line) return true;
    }
    return false;
}

bool view_table_cell_missing(const costs_gaps *gaps, uint32_t offset, uint32_t line) {
    uint32_t count = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    if (offset >= COSTS_MONTH_NIGHTS_CAP) return false;
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &gaps->gap[index];
        if (gap->kind != COSTS_GAP_CREW && gap->kind != COSTS_GAP_LINE) continue;
        if (((gap->nights >> offset) & 1u) != 0u && gap_has_line(gap, line)) return true;
    }
    return false;
}

bool view_table_day_has_gap(const costs_gaps *gaps, uint32_t offset) {
    uint32_t count = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    if (offset >= COSTS_MONTH_NIGHTS_CAP) return false;
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &gaps->gap[index];
        if (gap->kind != COSTS_GAP_CREW && gap->kind != COSTS_GAP_LINE) continue;
        if (((gap->nights >> offset) & 1u) != 0u) return true;
    }
    return false;
}

bool view_table_bill_missing(const costs_gaps *gaps, uint32_t line) {
    uint32_t count = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &gaps->gap[index];
        if (gap->kind == COSTS_GAP_BILL && gap->n_lines > 0 && gap->line[0] == line) return true;
    }
    return false;
}

bool view_table_line_vat_known(const costs_gaps *gaps, uint32_t line) {
    uint32_t count = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &gaps->gap[index];
        if (gap->kind != COSTS_GAP_CREW && gap->kind != COSTS_GAP_LINE) continue;
        if (gap_has_line(gap, line) && !gap->vat_known) return false;
    }
    return true;
}

bool view_table_line_priced(const costs_gaps *gaps, uint32_t line) {
    uint32_t count = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &gaps->gap[index];
        if (gap->kind != COSTS_GAP_CREW && gap->kind != COSTS_GAP_LINE) continue;
        if (gap_has_line(gap, line) && !gap->priced) return false;
    }
    return true;
}

bool view_table_bill_vat_known(const view_table_sheet_read *read, uint32_t line) {
    uint32_t count = read->gaps->count < COSTS_GAPS_MAX ? read->gaps->count : COSTS_GAPS_MAX;
    costs_fit_ask ask = {.book = read->input->book, .venue = read->input->venue, .line = line,
                         .day = read->input->first, .month_last = view_table_month_last(read->input->first)};
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &read->gaps->gap[index];
        if (gap->kind == COSTS_GAP_BILL && gap->n_lines > 0 && gap->line[0] == line) return gap->vat_known;
    }
    return costs_gaps_vat_of(&ask, NULL, NULL);
}

uint32_t view_table_gap_nights(const costs_gap *gap) {
    uint32_t total = 0;
    uint32_t mask = gap->kind == COSTS_GAP_BILL ? 0u : (gap->nights & ((UINT32_C(1) << COSTS_MONTH_NIGHTS_CAP) - 1u));
    for (uint32_t bit = 0; bit < COSTS_MONTH_NIGHTS_CAP; bit++) {
        if (((mask >> bit) & 1u) != 0u) total++;
    }
    return total;
}

uint32_t view_table_find_after(const view_table_scratch *scratch, const char head_id[VIEW_TABLE_HEAD_ID_BYTES], core_str_t after) {
    char identity[VIEW_TABLE_HEAD_ID_BYTES];
    if (after.len == 0u) return 0u;
    for (uint32_t index = 0; index < scratch->night_count; index++) {
        size_t length = view_table_night_id(scratch->nights[index], head_id, identity);
        if (length > 0u && core_str_eq((core_str_t){identity, length}, after)) return index + 1u;
    }
    return 0u;
}

static bool nightly_candidate(const costs_book *book, uint32_t line) {
    if (line == 0 || line > view_table_stored_lines(book)) return false;
    const costs_line *said = &book->line[line - 1u];
    return said->how != MONEY_COSTS_PER_MONTH && !costs_below_result(said);
}

static void record_suggestions(view_table_scratch *scratch, const costs_book *book, const costs_gaps *gaps) {
    uint32_t count = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &gaps->gap[index];
        if (gap->kind != COSTS_GAP_LINE || !gap->suggested || gap->n_lines == 0) continue;
        uint32_t line = gap->line[0];
        if (nightly_candidate(book, line) && scratch->line_gap[line - 1u] == 0u) scratch->line_gap[line - 1u] = index + 1u;
    }
}

static void add_row_cost(view_table_scratch *scratch, const costs_night_row *row) {
    uint32_t slot = row->line - 1u;
    int64_t next = 0;
    scratch->line_seen[slot] = 1u;
    if (!row->known || scratch->line_overflow[slot] != 0u) return;
    if (__builtin_add_overflow(scratch->line_cents[slot], row->cents, &next)) {
        scratch->line_overflow[slot] = 1u;
        scratch->line_cents[slot] = 0;
        return;
    }
    scratch->line_cents[slot] = next;
}

static void tally_day(const view_table_sheet_read *read, int32_t day) {
    view_table_scratch *scratch = read->scratch;
    costs_night_input one = {.book = read->input->book, .venue = read->input->venue, .sales = read->input->sales,
                             .picked = &scratch->month_work.picked, .day = day};
    uint32_t offset = (uint32_t)(day - read->input->first);
    uint32_t lines = view_table_stored_lines(read->input->book);
    costs_night_reckon(&one, &scratch->month_work.gathered, &scratch->month_work.reckoned);
    if (!view_table_took_place(read->input, &scratch->month_work.gathered, day)) return;
    if (scratch->night_count < COSTS_MONTH_NIGHTS_CAP) scratch->nights[scratch->night_count++] = day;
    for (uint32_t index = 0; index < scratch->month_work.reckoned.n_rows; index++) {
        const costs_night_row *row = &scratch->month_work.reckoned.row[index];
        if (nightly_candidate(read->input->book, row->line)) add_row_cost(scratch, row);
    }
    for (uint32_t line = 1; line <= lines; line++) {
        if (!nightly_candidate(read->input->book, line) || !view_table_cell_missing(read->gaps, offset, line)) continue;
        scratch->line_seen[line - 1u] = 1u;
        scratch->line_missing[line - 1u]++;
    }
}

static bool line_before(const view_table_scratch *scratch, uint32_t candidate, uint32_t held) {
    uint32_t left_miss = scratch->line_missing[candidate - 1u];
    uint32_t right_miss = scratch->line_missing[held - 1u];
    if ((left_miss > 0u) != (right_miss > 0u)) return left_miss > 0u;
    if (left_miss != right_miss) return left_miss > right_miss;
    if (scratch->line_cents[candidate - 1u] != scratch->line_cents[held - 1u]) {
        return scratch->line_cents[candidate - 1u] > scratch->line_cents[held - 1u];
    }
    return candidate < held;
}

static void insert_column(view_table_scratch *scratch, uint32_t line) {
    uint32_t position = 0;
    while (position < scratch->column_count && !line_before(scratch, line, scratch->columns[position])) position++;
    if (scratch->column_count < VIEW_TABLE_COLUMNS_MAX) {
        scratch->column_count++;
    } else if (position >= VIEW_TABLE_COLUMNS_MAX) {
        return;
    }
    for (uint32_t slot = scratch->column_count - 1u; slot > position; slot--) scratch->columns[slot] = scratch->columns[slot - 1u];
    scratch->columns[position] = line;
}

static uint32_t count_gap_nights(const view_table_sheet_read *read) {
    const view_table_scratch *scratch = read->scratch;
    uint32_t gaps = 0u;
    for (uint32_t index = 0u; index < scratch->night_count; index++) {
        uint32_t offset = (uint32_t)(scratch->nights[index] - read->input->first);
        if (view_table_day_has_gap(read->gaps, offset)) gaps++;
    }
    return gaps;
}

static void order_nights(const view_table_sheet_read *read) {
    view_table_scratch *scratch = read->scratch;
    int32_t ordered[COSTS_MONTH_NIGHTS_CAP];
    uint32_t placed = 0u;
    scratch->gap_night_count = count_gap_nights(read);
    if (scratch->gap_night_count > VIEW_TABLE_NIGHTS_PAGE_MAX) scratch->more_miss = scratch->gap_night_count - VIEW_TABLE_NIGHTS_PAGE_MAX;
    if (scratch->night_count <= VIEW_TABLE_NIGHTS_PAGE_MAX) return;
    for (uint32_t pass = 0u; pass < 2u; pass++) {
        bool want_gap = pass == 0u;
        for (uint32_t index = 0u; index < scratch->night_count; index++) {
            uint32_t offset = (uint32_t)(scratch->nights[index] - read->input->first);
            if (view_table_day_has_gap(read->gaps, offset) == want_gap) ordered[placed++] = scratch->nights[index];
        }
    }
    memcpy(scratch->nights, ordered, placed * sizeof ordered[0]);
}

static void count_more_bills(const view_table_sheet_read *read) {
    uint32_t lines = view_table_stored_lines(read->input->book);
    uint32_t missing = 0u;
    for (uint32_t line = 1u; line <= lines; line++) {
        if (view_table_bill_missing(read->gaps, line)) missing++;
    }
    if (missing > VIEW_TABLE_BILLS_PAGE_MAX) read->scratch->more_bills = missing - VIEW_TABLE_BILLS_PAGE_MAX;
}

void view_table_plan(const view_table_sheet_read *read) {
    view_table_scratch *scratch = read->scratch;
    int32_t last = view_table_month_last(read->input->first);
    uint32_t lines = view_table_stored_lines(read->input->book);
    memset(scratch, 0, sizeof *scratch);
    costs_pick(read->input->book, read->input->first, last, &scratch->month_work.picked);
    record_suggestions(scratch, read->input->book, read->gaps);
    if (read->input->tonight > read->input->first) {
        int32_t upto = read->input->tonight - 1 < last ? read->input->tonight - 1 : last;
        for (int32_t day = read->input->first; day <= upto; day++) tally_day(read, day);
    }
    order_nights(read);
    for (uint32_t line = 1; line <= lines; line++) {
        if (scratch->line_seen[line - 1u] == 0u) continue;
        scratch->total_lines++;
        insert_column(scratch, line);
    }
    if (scratch->total_lines > VIEW_TABLE_COLUMNS_MAX) scratch->left_out_count = scratch->total_lines - VIEW_TABLE_COLUMNS_MAX;
    count_more_bills(read);
}
