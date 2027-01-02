#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_money/src/ask_money_glue.h"
#include "systems/money/money/costs_ask/costs_ask.h"
#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_fill/costs_fill.h"
#include "systems/money/money/costs_words/costs_words.h"

enum { ASK_MONEY_MICROSECONDS = 1000000, ASK_MONEY_SHIFTS_BYTES = MONEY_VENUE_PER_EVENT * sizeof(money_venue_shifts_shift) };

_Static_assert(sizeof(costs_ask_plan) + ASK_MONEY_SHIFTS_BYTES + 2u * CORE_ARENA_MAX_ALIGN <= ASK_MONEY_ARENA_BYTES / 2u,
               "half the arena holds the work of a costs tool, so only very long arguments can leave no room");

static const char ask_money_no_room[] = "Refused: the arguments are too long to work with; send shorter ones. Nothing changed.";
static const char ask_money_cannot_write[] = "Refused: this cannot be written now. Nothing changed.";

static unsigned char *ask_money_reserve(const ask_money_run *run, const costs_ask_plan *plan, uint32_t index,
                                        uint32_t tail_bytes) {
    switch (plan->kind) {
        case MONEY_COSTS_LINE_ADDED: return ask_money_emit_costs_line_added(run->out, &plan->added, tail_bytes);
        case MONEY_COSTS_LINE_RENAMED:
            return ask_money_emit_costs_line_renamed(run->out, &plan->renamed, tail_bytes);
        case MONEY_COSTS_POSITION_SET:
            return ask_money_emit_costs_position_set(run->out, &plan->position, tail_bytes);
        case MONEY_COSTS_RATE_SET: return ask_money_emit_costs_rate_set(run->out, &plan->rate, tail_bytes);
        case MONEY_COSTS_USUAL_SET:
            return ask_money_emit_costs_usual_set(run->out, &plan->usual[index], tail_bytes);
        case MONEY_COSTS_PERSON_SET: return ask_money_emit_costs_person_set(run->out, &plan->person, tail_bytes);
        case MONEY_COSTS_ENTRY_SET: return ask_money_emit_costs_entry_set(run->out, &plan->entries[index], tail_bytes);
        case MONEY_COSTS_DAY_SET: return ask_money_emit_costs_day_set(run->out, &plan->day, tail_bytes);
        default: return ask_money_emit_costs_income_vat_set(run->out, &plan->income, tail_bytes);
    }
}

static uint32_t ask_money_fixed_bytes(uint16_t kind) {
    switch (kind) {
        case MONEY_COSTS_LINE_ADDED: return MONEY_COSTS_LINE_ADDED_BYTES;
        case MONEY_COSTS_LINE_RENAMED: return MONEY_COSTS_LINE_RENAMED_BYTES;
        case MONEY_COSTS_POSITION_SET: return MONEY_COSTS_POSITION_SET_BYTES;
        case MONEY_COSTS_RATE_SET: return MONEY_COSTS_RATE_SET_BYTES;
        case MONEY_COSTS_USUAL_SET: return MONEY_COSTS_USUAL_SET_BYTES;
        case MONEY_COSTS_PERSON_SET: return MONEY_COSTS_PERSON_SET_BYTES;
        case MONEY_COSTS_ENTRY_SET: return MONEY_COSTS_ENTRY_SET_BYTES;
        case MONEY_COSTS_DAY_SET: return MONEY_COSTS_DAY_SET_BYTES;
        default: return MONEY_COSTS_INCOME_VAT_SET_BYTES;
    }
}

static uint32_t ask_money_row_limit(uint16_t kind) {
    if (kind == MONEY_COSTS_ENTRY_SET) return COSTS_ASK_FILL_MAX;
    if (kind == MONEY_COSTS_USUAL_SET) return COSTS_LINES_CAP;
    return 1u;
}

static bool ask_money_facts_fit(const costs_ask_plan *plan, uint16_t *tail_bytes) {
    uint32_t fixed = ask_money_fixed_bytes(plan->kind);
    *tail_bytes = 0u;
    if (plan->count == 0u) return plan->outcome != MONEY_OUTCOME_CHANGED;
    if (plan->count > ask_money_row_limit(plan->kind)) return false;
    if (!core_narrow_u16(plan->tail.len, tail_bytes)) return false;
    if (*tail_bytes > EV_MAX_PAYLOAD_BYTES - fixed) return false;
    return *tail_bytes == 0u || plan->tail.ptr != NULL;
}

static bool ask_money_facts(const ask_money_run *run, const costs_ask_plan *plan, uint16_t tail_bytes) {
    for (uint32_t index = 0; index < plan->count; index++) {
        unsigned char *tail = ask_money_reserve(run, plan, index, tail_bytes);
        if (tail == NULL) return false;
        if (tail_bytes > 0u) memcpy(tail, plan->tail.ptr, tail_bytes);
        ev_commit(run->out);
    }
    return true;
}

static void ask_money_finish(const ask_money_run *run, const costs_ask_plan *plan, money_answered_money *answered) {
    uint16_t tail_bytes = 0u;
    if (!ask_money_facts_fit(plan, &tail_bytes)) {
        answered->outcome = MONEY_OUTCOME_REFUSED;
        ask_money_answer(answered, core_str_from_cstr(ask_money_cannot_write), run->out);
        return;
    }
    if (!ask_money_facts(run, plan, tail_bytes)) return;
    answered->outcome = plan->outcome;
    ask_money_answer(answered, core_buf_str(run->reader->text), run->out);
}

void ask_money_costs(const ask_money_run *run) {
    costs_ask_in input = {.reader = run->reader, .book = run->book, .venue = run->venue, .sales = run->sales,
                       .person = run->call->ticket.person,
                       .today = eutime_night(run->time_us / ASK_MONEY_MICROSECONDS, MONEY_VENUE_UTC_OFFSET_S),
                       .tool = run->call->ticket.tool};
    costs_ask_plan *plan = core_arena_alloc(run->arena, sizeof *plan, _Alignof(costs_ask_plan));
    money_answered_money answered = {.call = *run->call};
    input.shifts = core_arena_alloc(run->arena, ASK_MONEY_SHIFTS_BYTES, _Alignof(money_venue_shifts_shift));
    if (plan == NULL || input.shifts == NULL) {
        answered.outcome = MONEY_OUTCOME_REFUSED;
        ask_money_answer(&answered, core_str_from_cstr(ask_money_no_room), run->out);
        return;
    }
    if (input.tool == MONEY_TOOL_SET_COST || input.tool == MONEY_TOOL_SET_NIGHT_COSTS) costs_enter_plan_tool(&input, plan);
    else if (input.tool == MONEY_TOOL_FILL_COSTS || input.tool == MONEY_TOOL_ANSWER_COST_GAP) costs_fill_plan_tool(&input, plan);
    else costs_ask_plan_tool(&input, plan);
    if (ask_money_refused(run)) return;
    ask_money_finish(run, plan, &answered);
}
