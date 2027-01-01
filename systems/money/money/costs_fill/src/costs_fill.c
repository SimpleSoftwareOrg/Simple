#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "systems/money/money/costs_fill/src/costs_fill_part.h"

enum { COSTS_FILL_SHORTEST = 28 };

static int32_t month_last(int32_t first) {
    int32_t next = first + COSTS_FILL_SHORTEST;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    return next - 1;
}

static bool flag(costs_fill_call *call, const char *name) {
    args_field field = {.name = name, .wrong = "confirm and usual are true or false."};
    bool value = false;
    return args_bool(call->work.input->reader, &field, &value) == ARGS_GIVEN && value;
}

void costs_fill_refuse_row(costs_fill_call *call, uint32_t index, uint32_t line, const char *words) {
    costs_ask_refuse(&call->work, "row ");
    costs_words_number(call->work.text, index + 1u);
    if (line != 0u) {
        costs_words_text(call->work.text, " (\"");
        core_buf_put_str(call->work.text, costs_words_name(call->work.input->book, line));
        costs_words_text(call->work.text, "\")");
    }
    costs_words_text(call->work.text, ": ");
    costs_words_text(call->work.text, words);
    costs_words_text(call->work.text, " Nothing changed.");
}

bool costs_fill_read_month(costs_fill_call *call) {
    args_field month = {.name = "month", .missing = "month: required, as YYYY-MM.",
                        .wrong = "a month as YYYY-MM, between 2000-01 and 2099-12."};
    if (argday_month(call->work.input->reader, &month, &call->first) != ARGS_GIVEN) return false;
    if (call->first < MONEY_NIGHT_MIN || call->first > MONEY_NIGHT_MAX) {
        args_fail(call->work.input->reader, month.wrong);
        return false;
    }
    call->last = month_last(call->first);
    return true;
}

bool costs_fill_read_common(costs_fill_call *call) {
    args_field seen = {.name = "seen", .wrong = "seen: a whole number.", .low = 0,
                       .high = COSTS_ENTER_FACTS_IN_SEEN * (int64_t)MONEY_COSTS_FACT_MAX};
    call->work.confirmed = flag(call, "confirm");
    call->work.has_seen = args_i64(call->work.input->reader, &seen, &call->work.seen) == ARGS_GIVEN;
    if (!costs_fill_read_month(call)) return false;
    if (args_value(call->work.input->reader, "reason") != NULL) {
        if (!costs_ask_words(&call->work, "reason", MONEY_COSTS_REASON_MAX, &call->reason)) return false;
    }
    return !args_failing(call->work.input->reader);
}

void costs_fill_finish(costs_fill_call *call) {
    if (!costs_fill_settle_rows(call)) return;
    if (call->write_count == 0u) {
        costs_ask_unchanged(&call->work);
        return;
    }
    costs_fill_describe(call);
    costs_fill_settle(call);
}

static void plan_fill(costs_fill_call *call) {
    static const char *const names[] = {"month", "costs", "reason", "confirm", "seen"};
    if (!costs_ask_known(&call->work, names, sizeof names / sizeof names[0])) return;
    if (!costs_fill_read_common(call) || !costs_fill_read_rows(call)) return;
    costs_fill_finish(call);
}

static void plan_gap(costs_fill_call *call) {
    static const char *const names[] = {"month",    "gap",      "usual",    "number",   "amount",   "people_1",
                                        "people_2", "people_3", "people_4", "people_5", "people_6", "people_7",
                                        "people_8", "reason",   "confirm",  "seen"};
    costs_fill_gap_answer answer = {0};
    if (!costs_ask_known(&call->work, names, sizeof names / sizeof names[0])) return;
    if (!costs_fill_read_common(call) || !costs_fill_read_gap(call, &answer)) return;
    if (!costs_fill_expand_gap(call, &answer)) return;
    costs_fill_finish(call);
}

void costs_fill_plan_tool(const costs_ask_in *input, costs_ask_plan *plan) {
    costs_fill_call call = {.work = {.input = input, .plan = plan, .text = input->reader->text}};
    *plan = (costs_ask_plan){.outcome = MONEY_OUTCOME_BAD_ARGUMENTS};
    call.state = core_arena_alloc(input->reader->arena, sizeof *call.state, _Alignof(costs_fill_state));
    if (call.state == NULL) {
        costs_ask_refuse(&call.work, "this cannot be worked out now. Nothing changed.");
        return;
    }
    if (input->tool == MONEY_TOOL_FILL_COSTS) plan_fill(&call);
    else if (input->tool == MONEY_TOOL_ANSWER_COST_GAP) plan_gap(&call);
}
