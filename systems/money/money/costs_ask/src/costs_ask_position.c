#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_ask/src/costs_ask_part.h"

static uint8_t position_named(const costs_ask_work *work, core_str_t name) {
    for (uint32_t index = 0; index < MONEY_VENUE_POSITIONS_CAP; index++) {
        const money_venue_position *position = &work->input->venue->roster.position[index];
        if (position->number == 0) continue;
        if (costs_words_same(costs_words_stored(position->name, MONEY_VENUE_NAME_BYTES), name)) return position->number;
    }
    return 0;
}

static uint8_t asked_position(costs_ask_work *work) {
    core_str_t name = {0};
    uint8_t number = 0;
    if (!costs_ask_string(work, "position", &name, "position: required.")) return 0;
    number = position_named(work, name);
    if (number == 0) costs_ask_refuse_name(work, "the shift list has no position ", name);
    return number;
}

static bool may_hold(costs_ask_work *work, uint32_t line) {
    if (costs_comes_once(work->input->book, line)) {
        costs_ask_refuse(work, "a cost that comes once has no position. Nothing changed.");
        return false;
    }
    return true;
}

static bool free_position(costs_ask_work *work, const money_costs_position_set *said) {
    uint32_t holder = costs_position_taken(work->input->book, said->line, said->position, said->since_day);
    if (said->state != MONEY_COSTS_POSITION_IS_SET || holder == 0) return true;
    costs_ask_refuse(work, "this position belongs to the line \"");
    core_buf_put_str(work->text, costs_words_name(work->input->book, holder));
    costs_words_text(work->text, "\". End it there first. Nothing changed.");
    return false;
}

static bool already(const costs_ask_work *work, const money_costs_position_set *said) {
    bool holds = costs_position_holds(work->input->book, said->line, said->position, said->since_day);
    return holds == (said->state == MONEY_COSTS_POSITION_IS_SET);
}

static void describe(costs_ask_work *work, const money_costs_position_set *said) {
    const money_venue_position *position = money_venue_position_of(work->input->venue, said->position);
    costs_words_text(work->text, "From ");
    costs_words_day(work->text, said->since_day);
    costs_words_text(work->text, " the position ");
    if (position != NULL) core_buf_put_str(work->text, costs_words_stored(position->name, MONEY_VENUE_NAME_BYTES));
    costs_words_text(work->text, said->state == MONEY_COSTS_POSITION_IS_SET ? " counts for \"" : " no longer counts for \"");
    core_buf_put_str(work->text, costs_words_name(work->input->book, said->line));
    costs_words_text(work->text, "\".");
}

static void apply(costs_ask_work *work, money_costs_position_set said) {
    if (already(work, &said)) {
        costs_ask_unchanged(work);
        return;
    }
    if (!free_position(work, &said)) return;
    if (!costs_ask_room(work, work->input->book->n_positions, COSTS_POSITIONS_CAP, 1)) return;
    describe(work, &said);
    costs_ask_position_effect(work, &said);
    if (!costs_ask_settle(work, work->input->book->line[said.line - 1].fact)) return;
    said.fact = costs_ask_next(work);
    said.person = work->input->person;
    work->plan->position = said;
    work->plan->kind = MONEY_COSTS_POSITION_SET;
    work->plan->count = 1;
}

void costs_ask_position(costs_ask_work *work) {
    static const char *const names[] = {"line", "position", "from", "ended", "confirm", "seen"};
    money_costs_position_set said = {0};
    bool ended = false;
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0])) return;
    ended = costs_ask_flag(work, "ended");
    said.state = ended ? MONEY_COSTS_POSITION_IS_ENDED : MONEY_COSTS_POSITION_IS_SET;
    said.line = costs_ask_line(work, "line");
    if (said.line == 0) return;
    (void)costs_ask_date(work, "from", &said.since_day);
    said.position = asked_position(work);
    if (said.position == 0 || args_failing(work->input->reader) || !may_hold(work, said.line)) return;
    apply(work, said);
}
