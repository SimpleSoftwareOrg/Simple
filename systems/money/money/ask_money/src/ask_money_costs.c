#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ask_money/src/ask_money_glue.h"
#include "systems/money/money/costs_ask/costs_ask.h"
#include "systems/money/money/costs_words/costs_words.h"

static ev_bytes ask_money_fixed(const void *fact, uint32_t bytes) {
    return (ev_bytes){.bytes = fact, .len = bytes};
}

static ev_bytes ask_money_fact(const costs_ask_plan *plan, uint32_t index) {
    switch (plan->kind) {
        case MONEY_COSTS_LINE_ADDED: return ask_money_fixed(&plan->added, sizeof plan->added);
        case MONEY_COSTS_LINE_RENAMED: return ask_money_fixed(&plan->renamed, sizeof plan->renamed);
        case MONEY_COSTS_POSITION_SET: return ask_money_fixed(&plan->position, sizeof plan->position);
        case MONEY_COSTS_RATE_SET: return ask_money_fixed(&plan->rate, sizeof plan->rate);
        case MONEY_COSTS_USUAL_SET: return ask_money_fixed(&plan->usual[index], sizeof plan->usual[index]);
        default: return ask_money_fixed(&plan->income, sizeof plan->income);
    }
}

static void ask_money_facts(const ask_money_run *run, const costs_ask_plan *plan) {
    for (uint32_t index = 0; index < plan->count && index < COSTS_LINES_CAP; index++) {
        (void)ask_money_emit_costs(run->out, plan->kind, ask_money_fact(plan, index), plan->tail);
    }
}

void ask_money_costs(const ask_money_run *run) {
    costs_ask_in in = {.reader = run->reader, .book = run->book, .venue = run->venue, .sales = run->sales,
                       .person = run->call->ticket.person, .tool = run->call->ticket.tool};
    costs_ask_plan *plan = core_arena_alloc(run->arena, sizeof *plan, _Alignof(costs_ask_plan));
    money_answered_money answered = {.call = *run->call};
    in.shifts = core_arena_alloc(run->arena, MONEY_VENUE_PER_EVENT * sizeof *in.shifts, _Alignof(money_venue_shifts_shift));
    if (plan == NULL || in.shifts == NULL) return;
    costs_ask_plan_tool(&in, plan);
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
