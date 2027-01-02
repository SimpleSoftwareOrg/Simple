#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_ask/src/costs_ask_part.h"

static void start(costs_ask_work *work) {
    args_field seen = {.name = "seen", .wrong = "seen: a whole number.", .low = 0, .high = MONEY_COSTS_FACT_MAX};
    work->confirmed = costs_ask_flag(work, "confirm");
    work->back = costs_ask_flag(work, "take_back");
    work->has_seen = args_i64(work->input->reader, &seen, &work->seen) == ARGS_GIVEN;
}

typedef void (*costs_ask_fn)(costs_ask_work *work);

void costs_ask_plan_tool(const costs_ask_in *input, costs_ask_plan *plan) {
    static const costs_ask_fn tools[] = {costs_ask_add,  costs_ask_rename, costs_ask_position,
                                         costs_ask_rate, costs_ask_usual,  costs_ask_vat,
                                         costs_ask_list, costs_ask_person};
    costs_ask_work work = {.input = input, .plan = plan, .text = input->reader->text};
    uint32_t which = (uint32_t)input->tool - MONEY_TOOL_ADD_COST_LINE;
    *plan = (costs_ask_plan){.outcome = MONEY_OUTCOME_BAD_ARGUMENTS};
    if (input->tool == MONEY_TOOL_SET_TILL_DAY) {
        start(&work);
        costs_ask_day(&work);
        return;
    }
    if (which >= sizeof tools / sizeof tools[0]) return;
    start(&work);
    tools[which](&work);
}
