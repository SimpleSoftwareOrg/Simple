#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

static uint32_t stored_positions(const costs_book *book) {
    return book->n_positions < COSTS_POSITIONS_CAP ? book->n_positions : COSTS_POSITIONS_CAP;
}

static const costs_position *position_said(const costs_book *book, uint32_t line, uint8_t position, int32_t day) {
    const costs_position *best = NULL;
    for (uint32_t index = 0; index < stored_positions(book); index++) {
        const costs_position *said = &book->position[index];
        if (said->line != line || said->position != position || said->since_day > day) continue;
        if (best == NULL || said->since_day > best->since_day || (said->since_day == best->since_day && said->fact > best->fact))
            best = said;
    }
    return best;
}

bool costs_comes_once(const costs_book *book, uint32_t line) {
    if (line == 0 || line > book->n_lines || line > COSTS_LINES_CAP) return false;
    return book->line[line - 1].result == MONEY_COSTS_IS_ONCE;
}

bool costs_below_result(const costs_line *line) {
    return line->result == MONEY_COSTS_IS_INVESTMENT;
}

static bool claims(const costs_book *book, uint32_t line, uint8_t position, int32_t day) {
    const costs_position *said = position_said(book, line, position, day);
    if (said == NULL || said->state != MONEY_COSTS_POSITION_IS_SET) return false;
    return !costs_comes_once(book, line) && !costs_line_ended(book, line, day);
}

bool costs_position_holds(const costs_book *book, uint32_t line, uint8_t position, int32_t day) {
    if (!claims(book, line, position, day)) return false;
    for (uint32_t index = 0; index < stored_positions(book); index++) {
        const costs_position *said = &book->position[index];
        if (said->position != position || said->line == line) continue;
        if (claims(book, said->line, position, day)) return false;
    }
    return true;
}

bool costs_line_has_position(const costs_book *book, uint32_t line, int32_t day) {
    for (uint32_t index = 0; index < stored_positions(book); index++) {
        const costs_position *said = &book->position[index];
        if (said->line == line && costs_position_holds(book, line, said->position, day)) return true;
    }
    return false;
}

uint32_t costs_position_owner(const costs_book *book, uint8_t position, int32_t day) {
    for (uint32_t index = 0; index < stored_positions(book); index++) {
        const costs_position *said = &book->position[index];
        if (said->position == position && costs_position_holds(book, said->line, position, day)) return said->line;
    }
    return 0;
}

uint32_t costs_position_taken(const costs_book *book, uint32_t line, uint8_t position, int32_t since_day) {
    for (uint32_t index = 0; index < stored_positions(book); index++) {
        const costs_position *said = &book->position[index];
        int32_t from = said->since_day > since_day ? said->since_day : since_day;
        if (said->line == line || said->position != position) continue;
        if (claims(book, said->line, position, from)) return said->line;
    }
    return 0;
}

typedef struct crews {
    const costs_book *book;
    const money_costs_usual_set *extra;
} crews;

static uint32_t stored_usual(const costs_book *book) {
    return book->n_usual < COSTS_USUAL_CAP ? book->n_usual : COSTS_USUAL_CAP;
}

static uint32_t counted_usual(const crews *held) {
    return stored_usual(held->book) + (held->extra != NULL ? 1u : 0u);
}

static const money_costs_usual_set *usual_at(const crews *held, uint32_t index) {
    return index < stored_usual(held->book) ? &held->book->usual[index] : held->extra;
}

static bool usual_alive(const crews *held, const money_costs_usual_set *usual) {
    if (usual->state != MONEY_COSTS_USUAL_IS_SET) return false;
    for (uint32_t index = 0; index < counted_usual(held); index++) {
        const money_costs_usual_set *other = usual_at(held, index);
        if (other->line == usual->line && other->replaces == usual->fact && other->fact > usual->fact) return false;
    }
    return true;
}

static bool usual_older(const money_costs_usual_set *usual, const money_costs_usual_set *than) {
    if (than == NULL) return false;
    if (usual->since_day != than->since_day) return usual->since_day < than->since_day;
    return usual->fact < than->fact;
}

static bool usual_speaks(const money_costs_usual_set *usual, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES],
                         const costs_when *when) {
    uint32_t bit = (uint32_t)1 << (when->weekday % MONEY_COSTS_WEEKDAYS);
    if (usual->line != line || usual->since_day > when->day || (usual->days & bit) == 0) return false;
    return costs_same_id(usual->series, series);
}

static const money_costs_usual_set *usual_of(const crews *held, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                             const costs_when *when) {
    const money_costs_usual_set *best = NULL;
    for (uint32_t index = 0; index < counted_usual(held); index++) {
        const money_costs_usual_set *usual = usual_at(held, index);
        if (!usual_speaks(usual, line, series, when) || usual_older(usual, best)) continue;
        if (usual_alive(held, usual)) best = usual;
    }
    return best;
}

costs_usual_answer costs_usual_with(const costs_book *book, const money_costs_usual_set *extra, uint32_t line,
                                    const costs_when *when) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    crews held = {.book = book, .extra = extra};
    const money_costs_usual_set *usual = usual_of(&held, line, when->series, when);
    if (usual == NULL) usual = usual_of(&held, line, every, when);
    return (costs_usual_answer){.number = usual == NULL ? 0 : usual->number, .said = usual != NULL};
}

bool costs_usual_for(const costs_book *book, uint32_t line, const costs_when *when, uint32_t *number) {
    costs_usual_answer answer = costs_usual_with(book, NULL, line, when);
    *number = answer.number;
    return answer.said;
}

bool costs_usual_own(const costs_book *book, uint32_t line, const costs_when *when, uint32_t *number) {
    crews held = {.book = book};
    const money_costs_usual_set *usual = usual_of(&held, line, when->series, when);
    *number = usual == NULL ? 0 : usual->number;
    return usual != NULL;
}

bool costs_usual_stands(const costs_book *book, const money_costs_usual_set *usual) {
    crews held = {.book = book};
    return usual_alive(&held, usual);
}
