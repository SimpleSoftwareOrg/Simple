#include "systems/money/money/ask_money/ask_money_sheet.h"

#include <string.h>

#include "lib/view/args/args.h"
#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_fill/costs_fill.h"

_Static_assert((int)ASK_MONEY_SHEET_EVENT_BYTES == (int)COSTS_ASK_EVENT_BYTES, "the sheet has room for the event of a look");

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
