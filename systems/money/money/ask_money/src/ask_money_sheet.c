#include "systems/money/money/ask_money/ask_money_sheet.h"

#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/args/args.h"
#include "systems/money/money/costs_ask/costs_ask.h"
#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_fill/costs_fill.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"
#include "systems/money/money/view_table/view_table_sheet.h"

_Static_assert((int)ASK_MONEY_SHEET_EVENT_BYTES == (int)COSTS_ASK_EVENT_BYTES, "the sheet has room for the event of a look");
_Static_assert((int)ASK_MONEY_SHEET_COLUMNS_MAX == (int)VIEW_TABLE_COLUMNS_MAX, "column count matches view_table");
_Static_assert((int)ASK_MONEY_SHEET_SAVE_MAX == (int)COSTS_GAPS_SAVE_MAX, "save count matches costs_gaps");
_Static_assert((int)ASK_MONEY_SHEET_HEAD_ID_BYTES == (int)VIEW_TABLE_HEAD_ID_BYTES, "head id size matches view_table");
_Static_assert((int)ASK_MONEY_SHEET_NIGHTS_MAX == (int)COSTS_MONTH_NIGHTS_CAP, "night count matches costs_month");
_Static_assert((int)COSTS_LINES_CAP <= 64, "missing_bills holds every cost line");

enum { ASK_MONEY_SHEET_SHORTEST_MONTH = 28 };

ask_money_sheet_rc ask_money_sheet_set_cost(const ask_money_sheet_read *read, ask_money_sheet_cost *cost) {
    args_reader reader;
    costs_ask_in input = {.reader = &reader, .person = read->person, .tool = MONEY_TOOL_SET_COST, .book = read->book,
                          .venue = read->venue, .sales = read->sales, .today = read->today};
    costs_ask_plan *plan = core_arena_alloc(read->arena, sizeof *plan, _Alignof(costs_ask_plan));
    input.shifts = core_arena_alloc(read->arena, MONEY_VENUE_PER_EVENT * sizeof *input.shifts, _Alignof(money_venue_shifts_shift));
    memset(cost, 0, sizeof *cost);
    if (plan == NULL || input.shifts == NULL || input.book == NULL || input.venue == NULL || input.sales == NULL) return ASK_MONEY_SHEET_UNREADABLE;
    if (!args_open(&reader, read->arena, read->arguments, read->text)) return ASK_MONEY_SHEET_UNREADABLE;
    costs_enter_plan_tool(&input, plan);
    if (!plan->look.stands || args_failing(&reader)) return ASK_MONEY_SHEET_REFUSED;
    core_buf_truncate(read->text, plan->look.said_bytes);
    cost->seen = plan->look.seen;
    cost->amount_cents = plan->entry.amount_cents;
    memcpy(cost->event, plan->look.event, sizeof cost->event);
    return ASK_MONEY_SHEET_STANDS;
}

static ask_money_sheet_rc ask_money_sheet_fill_tool(const ask_money_sheet_read *read, uint16_t tool, ask_money_sheet_gap *gap) {
    args_reader reader;
    costs_ask_in input = {.reader = &reader, .person = read->person, .tool = tool, .book = read->book,
                          .venue = read->venue, .sales = read->sales, .today = read->today};
    costs_ask_plan *plan = core_arena_alloc(read->arena, sizeof *plan, _Alignof(costs_ask_plan));
    input.shifts = core_arena_alloc(read->arena, MONEY_VENUE_PER_EVENT * sizeof *input.shifts, _Alignof(money_venue_shifts_shift));
    memset(gap, 0, sizeof *gap);
    if (plan == NULL || input.shifts == NULL || input.book == NULL || input.venue == NULL || input.sales == NULL) return ASK_MONEY_SHEET_UNREADABLE;
    if (!args_open(&reader, read->arena, read->arguments, read->text)) return ASK_MONEY_SHEET_UNREADABLE;
    costs_fill_plan_tool(&input, plan);
    if (!plan->look.stands || args_failing(&reader)) return ASK_MONEY_SHEET_REFUSED;
    core_buf_truncate(read->text, plan->look.said_bytes);
    gap->seen = plan->look.seen;
    return ASK_MONEY_SHEET_STANDS;
}

ask_money_sheet_rc ask_money_sheet_answer_gap(const ask_money_sheet_read *read, ask_money_sheet_gap *gap) {
    return ask_money_sheet_fill_tool(read, MONEY_TOOL_ANSWER_COST_GAP, gap);
}

ask_money_sheet_rc ask_money_sheet_fill_costs(const ask_money_sheet_read *read, ask_money_sheet_gap *filled) {
    return ask_money_sheet_fill_tool(read, MONEY_TOOL_FILL_COSTS, filled);
}

ask_money_sheet_rc ask_money_sheet_set_till_day(const ask_money_sheet_read *read, ask_money_sheet_gap *day) {
    args_reader reader;
    costs_ask_in input = {.reader = &reader, .person = read->person, .tool = MONEY_TOOL_SET_TILL_DAY, .book = read->book,
                          .venue = read->venue, .sales = read->sales, .today = read->today};
    costs_ask_plan *plan = core_arena_alloc(read->arena, sizeof *plan, _Alignof(costs_ask_plan));
    memset(day, 0, sizeof *day);
    if (plan == NULL || input.book == NULL || input.venue == NULL || input.sales == NULL) return ASK_MONEY_SHEET_UNREADABLE;
    if (!args_open(&reader, read->arena, read->arguments, read->text)) return ASK_MONEY_SHEET_UNREADABLE;
    costs_ask_plan_tool(&input, plan);
    if (!plan->look.stands || args_failing(&reader)) return ASK_MONEY_SHEET_REFUSED;
    core_buf_truncate(read->text, plan->look.said_bytes);
    day->seen = plan->look.seen;
    return ASK_MONEY_SHEET_STANDS;
}

static int32_t sheet_month_last(int32_t first) {
    int32_t next = first + ASK_MONEY_SHEET_SHORTEST_MONTH;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    return next - 1;
}

static bool gap_names_line(const costs_gap *gap, uint32_t line) {
    uint32_t limit = gap->n_lines < COSTS_GAP_LINES_MAX ? gap->n_lines : COSTS_GAP_LINES_MAX;
    for (uint32_t slot = 0u; slot < limit; slot++) {
        if (gap->line[slot] == line) return true;
    }
    return false;
}

static void record_missing_from_gap(const costs_gap *gap, ask_money_sheet_table_plan *columns) {
    if (gap->kind == COSTS_GAP_BILL) {
        if (gap->n_lines > 0u && gap->line[0] > 0u && gap->line[0] <= COSTS_LINES_CAP) {
            columns->missing_bills |= UINT64_C(1) << (gap->line[0] - 1u);
        }
        return;
    }
    if (gap->kind != COSTS_GAP_CREW && gap->kind != COSTS_GAP_LINE) return;
    for (uint32_t col = 0u; col < columns->count; col++) {
        if (gap_names_line(gap, columns->line[col])) columns->missing_nights[col] |= gap->nights;
    }
}

static void record_table_missing(const costs_gaps *gaps, ask_money_sheet_table_plan *columns) {
    uint32_t count = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0u; index < count; index++) {
        record_missing_from_gap(&gaps->gap[index], columns);
    }
}

static void record_live_events(const ask_money_sheet_read *read, view_table_scratch *scratch, int32_t first,
                               ask_money_sheet_table_plan *columns) {
    int32_t last = sheet_month_last(first);
    int32_t upto = read->today - 1 < last ? read->today - 1 : last;
    for (int32_t day = first; day <= upto; day++) {
        costs_night_cursor cursor = {.step = 0u};
        uint32_t live = 0u;
        while (costs_night_next_event(read->venue, day, &cursor, &scratch->month_work.gathered.met)) {
            if (!scratch->month_work.gathered.met.cancelled) live++;
        }
        columns->live_events[day - first] = core_at_most_u8(live, UINT8_MAX);
    }
}

static void fill_column_info(const ask_money_sheet_read *read, const costs_gaps *gaps, const view_table_scratch *scratch,
                             ask_money_sheet_table_plan *columns) {
    columns->count = scratch->column_count;
    for (uint32_t col = 0u; col < columns->count; col++) {
        columns->line[col] = scratch->columns[col];
        columns->unit[col] = view_table_sheet_unit(read->book, gaps, columns->line[col]);
    }
    record_table_missing(gaps, columns);
}

bool ask_money_sheet_table_columns(const ask_money_sheet_read *read, int32_t first, ask_money_sheet_table_plan *columns) {
    costs_month *month = core_arena_alloc(read->arena, sizeof *month, _Alignof(costs_month));
    costs_gaps *gaps = core_arena_alloc(read->arena, sizeof *gaps, _Alignof(costs_gaps));
    view_table_scratch *scratch = core_arena_alloc(read->arena, sizeof *scratch, _Alignof(view_table_scratch));
    memset(columns, 0, sizeof *columns);
    if (month == NULL || gaps == NULL || scratch == NULL || read->book == NULL || read->venue == NULL || read->sales == NULL) return false;
    costs_month_input input = {.book = read->book, .venue = read->venue, .sales = read->sales, .first = first, .tonight = read->today};
    costs_month_reckon(&input, &scratch->month_work, month);
    costs_gaps_find(&input, &scratch->month_work, gaps);
    view_table_sheet_read table_read = {.input = &input, .month = month, .gaps = gaps, .scratch = scratch, .part = VIEW_TABLE_PART_HEAD};
    if (!view_table_sheet_plan(&table_read)) return false;
    fill_column_info(read, gaps, scratch, columns);
    record_live_events(read, scratch, first, columns);
    view_table_columns cols = {.line = columns->line, .gaps = gaps, .count = columns->count, .first = first};
    return view_table_sheet_head_id(read->book, &cols, columns->head_id);
}

bool ask_money_sheet_line_vat(const ask_money_sheet_read *read, uint32_t line, int32_t day, uint16_t *vat) {
    int32_t first = day;
    while (first > 0 && !costs_month_start(first)) first--;
    costs_fit_ask ask = {.book = read->book, .venue = read->venue, .line = line,
                         .day = day, .month_last = sheet_month_last(first)};
    return costs_gaps_vat_of(&ask, vat, NULL);
}
