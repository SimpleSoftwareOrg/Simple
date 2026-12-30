#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

static uint32_t stored_salaried(const costs_book *book) {
    return book->n_salaried < COSTS_SALARIED_CAP ? book->n_salaried : COSTS_SALARIED_CAP;
}

bool costs_person_stands(const costs_book *book, const money_costs_person_set *said) {
    for (uint32_t index = 0; index < stored_salaried(book); index++) {
        const money_costs_person_set *other = &book->salaried[index];
        if (other->whom == said->whom && other->replaces == said->fact && other->fact > said->fact) return false;
    }
    return true;
}

static bool person_older(const money_costs_person_set *said, const money_costs_person_set *than) {
    if (than == NULL) return false;
    if (said->since_day != than->since_day) return said->since_day < than->since_day;
    return said->fact < than->fact;
}

static const money_costs_person_set *person_best(const costs_book *book, uint32_t whom, int32_t day, uint32_t taken) {
    const money_costs_person_set *best = NULL;
    for (uint32_t index = 0; index < stored_salaried(book); index++) {
        const money_costs_person_set *said = &book->salaried[index];
        if (said->whom != whom || said->since_day > day || said->fact == taken || person_older(said, best)) continue;
        if (costs_person_stands(book, said)) best = said;
    }
    return best;
}

bool costs_person_salaried(const costs_book *book, uint32_t whom, int32_t day) {
    const money_costs_person_set *best = person_best(book, whom, day, 0);
    return best != NULL && best->state == MONEY_COSTS_PERSON_IS_COVERED;
}

bool costs_person_salaried_after(const costs_book *book, const money_costs_person_set *next, int32_t day) {
    const money_costs_person_set *best = person_best(book, next->whom, day, next->replaces);
    if (next->since_day <= day && (best == NULL || next->since_day >= best->since_day)) best = next;
    return best != NULL && best->state == MONEY_COSTS_PERSON_IS_COVERED;
}
