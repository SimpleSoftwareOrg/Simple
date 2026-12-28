#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/ask_money/src/ask_money_glue.h"
#include "systems/money/money/costs_ask/costs_ask.h"
#include "systems/money/money/costs_words/costs_words.h"

static unsigned char *ask_money_reserve(const ask_money_run *run, const costs_ask_plan *plan, uint32_t index,
                                        uint32_t tail_bytes) {
    switch (plan->kind) {
        case MONEY_COSTS_LINE_ADDED: return ask_money_emit_money_costs_line_added(run->out, &plan->added, tail_bytes);
        case MONEY_COSTS_LINE_RENAMED:
            return ask_money_emit_money_costs_line_renamed(run->out, &plan->renamed, tail_bytes);
        case MONEY_COSTS_POSITION_SET:
            return ask_money_emit_money_costs_position_set(run->out, &plan->position, tail_bytes);
        case MONEY_COSTS_RATE_SET: return ask_money_emit_money_costs_rate_set(run->out, &plan->rate, tail_bytes);
        case MONEY_COSTS_USUAL_SET:
            return ask_money_emit_money_costs_usual_set(run->out, &plan->usual[index], tail_bytes);
        case MONEY_COSTS_PERSON_SET: return ask_money_emit_money_costs_person_set(run->out, &plan->person, tail_bytes);
        default: return ask_money_emit_money_costs_income_vat_set(run->out, &plan->income, tail_bytes);
    }
}

static void ask_money_facts(const ask_money_run *run, const costs_ask_plan *plan) {
    uint32_t tail_bytes = (uint32_t)(plan->tail.len & UINT16_MAX);
    for (uint32_t index = 0; index < plan->count && index < COSTS_LINES_CAP; index++) {
        unsigned char *tail = ask_money_reserve(run, plan, index, tail_bytes);
        if (tail == NULL) return;
        if (tail_bytes > 0u) memcpy(tail, plan->tail.ptr, tail_bytes);
        ev_commit(run->out);
    }
}

void ask_money_costs(const ask_money_run *run) {
    costs_ask_in input = {.reader = run->reader, .book = run->book, .venue = run->venue, .sales = run->sales,
                       .person = run->call->ticket.person, .tool = run->call->ticket.tool};
    costs_ask_plan *plan = core_arena_alloc(run->arena, sizeof *plan, _Alignof(costs_ask_plan));
    money_answered_money answered = {.call = *run->call};
    input.shifts = core_arena_alloc(run->arena, MONEY_VENUE_PER_EVENT * sizeof *input.shifts, _Alignof(money_venue_shifts_shift));
    if (plan == NULL || input.shifts == NULL) return;
    costs_ask_plan_tool(&input, plan);
    if (ask_money_refused(run)) return;
    ask_money_facts(run, plan);
    answered.outcome = plan->outcome;
    ask_money_answer(&answered, core_buf_str(run->reader->text), run->out);
}

void ask_money_list_costs(const ask_money_run *run) {
    money_answered_money answered = {.call = *run->call, .outcome = MONEY_OUTCOME_READ};
    costs_words_from from = {.book = run->book, .venue = run->venue, .day = run->today};
    char *room = core_arena_alloc(run->arena, COSTS_WORDS_LIST_ROOM, 1);
    core_buf_t text;
    ask_money_known(run, NULL, 0);
    if (ask_money_refused(run) || room == NULL) return;
    (void)core_buf_init(&text, room, COSTS_WORDS_LIST_ROOM);
    costs_words_list(&text, &from);
    ask_money_answer(&answered, core_buf_str(&text), run->out);
}
