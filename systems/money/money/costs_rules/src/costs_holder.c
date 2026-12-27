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

bool costs_position_holds(const costs_book *book, uint32_t line, uint8_t position, int32_t day) {
    const costs_position *said = position_said(book, line, position, day);
    return said != NULL && said->state == MONEY_COSTS_POSITION_IS_SET;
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
        if (costs_position_holds(book, said->line, position, from)) return said->line;
    }
    return 0;
}

static uint32_t stored_usual(const costs_book *book) {
    return book->n_usual < COSTS_USUAL_CAP ? book->n_usual : COSTS_USUAL_CAP;
}

static bool usual_alive(const costs_book *book, const money_costs_usual_set *usual) {
    if (usual->state != MONEY_COSTS_USUAL_IS_SET) return false;
    for (uint32_t index = 0; index < stored_usual(book); index++) {
        const money_costs_usual_set *other = &book->usual[index];
        if (other->line == usual->line && other->replaces == usual->fact && other->fact > usual->fact) return false;
    }
    return true;
}

static bool usual_older(const money_costs_usual_set *usual, const money_costs_usual_set *than) {
    if (than == NULL) return false;
    if (usual->since_day != than->since_day) return usual->since_day < than->since_day;
    return usual->fact < than->fact;
}

static const money_costs_usual_set *usual_of(const costs_book *book, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                             int32_t day) {
    const money_costs_usual_set *best = NULL;
    for (uint32_t index = 0; index < stored_usual(book); index++) {
        const money_costs_usual_set *usual = &book->usual[index];
        if (usual->line != line || usual->since_day > day || !costs_same_id(usual->series, series)) continue;
        if (usual_older(usual, best)) continue;
        if (usual_alive(book, usual)) best = usual;
    }
    return best;
}

uint32_t costs_usual_for(const costs_book *book, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES], int32_t day) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    const money_costs_usual_set *usual = usual_of(book, line, series, day);
    if (usual == NULL) usual = usual_of(book, line, every, day);
    return usual == NULL ? 0 : usual->number;
}
