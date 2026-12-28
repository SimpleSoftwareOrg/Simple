#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

typedef struct incomes {
    const costs_book *book;
    const money_costs_income_vat_set *extra;
} incomes;

static uint32_t stored_income(const costs_book *book) {
    return book->n_income < COSTS_INCOME_CAP ? book->n_income : COSTS_INCOME_CAP;
}

static uint32_t counted_income(const incomes *held) {
    return stored_income(held->book) + (held->extra != NULL ? 1u : 0u);
}

static const money_costs_income_vat_set *income_at(const incomes *held, uint32_t index) {
    return index < stored_income(held->book) ? &held->book->income[index] : held->extra;
}

static bool income_alive(const incomes *held, const money_costs_income_vat_set *said, uint8_t which) {
    if (said->state != MONEY_COSTS_INCOME_VAT_IS_SET) return false;
    for (uint32_t index = 0; index < counted_income(held); index++) {
        const money_costs_income_vat_set *other = income_at(held, index);
        if (other->replaces == said->fact && other->fact > said->fact && (other->said & which) != 0) return false;
    }
    return true;
}

static bool income_older(const money_costs_income_vat_set *said, const money_costs_income_vat_set *than) {
    if (than == NULL) return false;
    if (said->since_day != than->since_day) return said->since_day < than->since_day;
    return said->fact < than->fact;
}

static const money_costs_income_vat_set *income_for(const incomes *held, int32_t day, uint8_t which) {
    const money_costs_income_vat_set *best = NULL;
    for (uint32_t index = 0; index < counted_income(held); index++) {
        const money_costs_income_vat_set *said = income_at(held, index);
        if ((said->said & which) == 0 || said->since_day > day || income_older(said, best)) continue;
        if (income_alive(held, said, which)) best = said;
    }
    return best;
}

costs_income costs_income_with(const costs_book *book, const money_costs_income_vat_set *extra, int32_t day) {
    incomes held = {.book = book, .extra = extra};
    costs_income answer = {.said = 0};
    const money_costs_income_vat_set *bar = income_for(&held, day, MONEY_COSTS_INCOME_BAR);
    const money_costs_income_vat_set *door = income_for(&held, day, MONEY_COSTS_INCOME_DOOR);
    const money_costs_income_vat_set *other = income_for(&held, day, MONEY_COSTS_INCOME_OTHER);
    if (bar != NULL) answer.bar_vat = bar->bar_vat;
    if (door != NULL) answer.door_vat = door->door_vat;
    if (other != NULL) answer.other_vat = other->other_vat;
    if (bar != NULL) answer.said |= MONEY_COSTS_INCOME_BAR;
    if (door != NULL) answer.said |= MONEY_COSTS_INCOME_DOOR;
    if (other != NULL) answer.said |= MONEY_COSTS_INCOME_OTHER;
    return answer;
}

costs_income costs_income_vat(const costs_book *book, int32_t day) {
    return costs_income_with(book, NULL, day);
}

bool costs_income_stands(const costs_book *book, const money_costs_income_vat_set *said, uint8_t which) {
    incomes held = {.book = book};
    return income_alive(&held, said, which);
}
