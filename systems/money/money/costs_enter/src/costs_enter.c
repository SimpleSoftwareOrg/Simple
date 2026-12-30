#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/src/costs_enter_part.h"

/* seen is the sum of two facts: the one of the line and the newest entry of it. */
enum { COSTS_ENTER_FACTS_IN_SEEN = 2 };

static bool flag(costs_enter_call *call, const char *name) {
    args_field field = {.name = name, .wrong = "confirm, take_back and estimated are true or false."};
    bool value = false;
    return args_bool(call->work.input->reader, &field, &value) == ARGS_GIVEN && value;
}

static void start(costs_enter_call *call) {
    args_field seen = {.name = "seen", .wrong = "seen: a whole number.", .low = 0,
                       .high = COSTS_ENTER_FACTS_IN_SEEN * (int64_t)MONEY_COSTS_FACT_MAX};
    call->work.confirmed = flag(call, "confirm");
    call->work.back = flag(call, "take_back");
    call->work.has_seen = args_i64(call->work.input->reader, &seen, &call->work.seen) == ARGS_GIVEN;
}

static bool known(costs_enter_call *call) {
    static const char *const names[] = {"line",   "date",  "month",     "event",  "amount",     "number",    "vat",
                                        "paid",   "estimated", "part",  "reason", "moved_from", "take_back", "confirm",
                                        "seen",   "moved_event"};
    return costs_ask_known(&call->work, names, sizeof names / sizeof names[0]);
}

static void plan_entry(costs_enter_call *call) {
    if (!costs_enter_read(call) || !costs_enter_place(call) || !costs_enter_build(call)) return;
    costs_enter_describe(call);
    costs_enter_settle(call);
}

void costs_enter_plan_tool(const costs_ask_in *input, costs_ask_plan *plan) {
    costs_enter_call call = {.work = {.input = input, .plan = plan, .text = input->reader->text}};
    *plan = (costs_ask_plan){.outcome = MONEY_OUTCOME_BAD_ARGUMENTS};
    if (input->tool != MONEY_TOOL_SET_COST || !known(&call)) return;
    start(&call);
    call.line = costs_ask_line(&call.work, "line");
    if (call.line == 0) return;
    call.how = input->book->line[call.line - 1].how;
    call.room = core_arena_alloc(input->reader->arena, sizeof *call.room, _Alignof(costs_enter_room));
    if (call.room == NULL) {
        costs_ask_refuse(&call.work, "this cannot be worked out now. Nothing changed.");
        return;
    }
    plan_entry(&call);
}
