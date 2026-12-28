#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

static uint32_t stored_income(const costs_book *book) {
    return book->n_income < COSTS_INCOME_CAP ? book->n_income : COSTS_INCOME_CAP;
}

static bool income_alive(const costs_book *book, const money_costs_income_vat_set *said, uint8_t which) {
    if (said->state != MONEY_COSTS_INCOME_VAT_IS_SET) return false;
    for (uint32_t index = 0; index < stored_income(book); index++) {
        const money_costs_income_vat_set *other = &book->income[index];
        if (other->replaces == said->fact && other->fact > said->fact && (other->said & which) != 0) return false;
    }
    return true;
}

static bool income_older(const money_costs_income_vat_set *said, const money_costs_income_vat_set *than) {
    if (than == NULL) return false;
    if (said->since_day != than->since_day) return said->since_day < than->since_day;
    return said->fact < than->fact;
}

static const money_costs_income_vat_set *income_for(const costs_book *book, int32_t day, uint8_t which) {
    const money_costs_income_vat_set *best = NULL;
    for (uint32_t index = 0; index < stored_income(book); index++) {
        const money_costs_income_vat_set *said = &book->income[index];
        if ((said->said & which) == 0 || said->since_day > day || income_older(said, best)) continue;
        if (income_alive(book, said, which)) best = said;
    }
    return best;
}

costs_income costs_income_vat(const costs_book *book, int32_t day) {
    costs_income held = {.said = 0};
    const money_costs_income_vat_set *bar = income_for(book, day, MONEY_COSTS_INCOME_BAR);
    const money_costs_income_vat_set *door = income_for(book, day, MONEY_COSTS_INCOME_DOOR);
    const money_costs_income_vat_set *other = income_for(book, day, MONEY_COSTS_INCOME_OTHER);
    if (bar != NULL) held.bar_vat = bar->bar_vat;
    if (door != NULL) held.door_vat = door->door_vat;
    if (other != NULL) held.other_vat = other->other_vat;
    if (bar != NULL) held.said |= MONEY_COSTS_INCOME_BAR;
    if (door != NULL) held.said |= MONEY_COSTS_INCOME_DOOR;
    if (other != NULL) held.said |= MONEY_COSTS_INCOME_OTHER;
    return held;
}
