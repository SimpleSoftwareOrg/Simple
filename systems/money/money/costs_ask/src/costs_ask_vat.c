#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/money/money/costs_ask/src/costs_ask_part.h"

enum { COSTS_ASK_VAT_HUNDREDTHS = 10000 };

static void read_part(costs_ask_work *work, const char *name, uint8_t bit, money_costs_income_vat_set *said) {
    int64_t hundredths = 0;
    uint16_t vat = 0;
    if (!costs_ask_hundredths(work, name, COSTS_ASK_VAT_HUNDREDTHS, &hundredths)) return;
    vat = core_at_most_u16((uint64_t)hundredths, COSTS_ASK_VAT_HUNDREDTHS);
    if (bit == MONEY_COSTS_INCOME_BAR) said->bar_vat = vat;
    else if (bit == MONEY_COSTS_INCOME_DOOR) said->door_vat = vat;
    else said->other_vat = vat;
    said->said = ((said->said | bit) & MONEY_COSTS_INCOME_ALL);
}

static bool part_as_said(uint8_t bit, const money_costs_income_vat_set *said, costs_income now) {
    if ((said->said & bit) == 0) return true;
    if ((now.said & bit) == 0) return false;
    if (bit == MONEY_COSTS_INCOME_BAR) return now.bar_vat == said->bar_vat;
    if (bit == MONEY_COSTS_INCOME_DOOR) return now.door_vat == said->door_vat;
    return now.other_vat == said->other_vat;
}

static bool already(const costs_ask_work *work, const money_costs_income_vat_set *said) {
    costs_income now = costs_income_vat(work->input->book, said->since_day);
    return part_as_said(MONEY_COSTS_INCOME_BAR, said, now) && part_as_said(MONEY_COSTS_INCOME_DOOR, said, now) &&
           part_as_said(MONEY_COSTS_INCOME_OTHER, said, now);
}

static void put_part(costs_ask_work *work, const char *name, bool said, uint16_t vat) {
    if (!said) return;
    costs_words_text(work->text, name);
    costs_words_percent(work->text, vat);
}

static void describe(costs_ask_work *work, const money_costs_income_vat_set *said) {
    costs_words_text(work->text, "VAT contained in the income from ");
    costs_words_day(work->text, said->since_day);
    costs_words_text(work->text, ":");
    put_part(work, " bar ", (said->said & MONEY_COSTS_INCOME_BAR) != 0, said->bar_vat);
    put_part(work, " door ", (said->said & MONEY_COSTS_INCOME_DOOR) != 0, said->door_vat);
    put_part(work, " other tills ", (said->said & MONEY_COSTS_INCOME_OTHER) != 0, said->other_vat);
    costs_words_text(work->text, ".");
}

uint32_t costs_ask_newest_income(const costs_book *book) {
    uint32_t newest = 0;
    for (uint32_t index = 0; index < book->n_income && index < COSTS_INCOME_CAP; index++) {
        if (book->income[index].fact > newest) newest = book->income[index].fact;
    }
    return newest;
}

static void apply(costs_ask_work *work, money_costs_income_vat_set said) {
    if (already(work, &said)) {
        costs_ask_unchanged(work);
        return;
    }
    if (!costs_ask_room(work, work->input->book->n_income, COSTS_INCOME_CAP, 1)) return;
    said.fact = costs_ask_next(work);
    describe(work, &said);
    costs_ask_vat_effect(work, &said);
    if (!costs_ask_settle(work, costs_ask_newest_income(work->input->book))) return;
    said.fact = costs_ask_next(work);
    said.person = work->input->person;
    work->plan->income = said;
    work->plan->kind = MONEY_COSTS_INCOME_VAT_SET;
    work->plan->count = 1;
}

void costs_ask_vat(costs_ask_work *work) {
    static const char *const names[] = {"from", "bar_vat", "door_vat", "other", "confirm", "seen", "take_back"};
    money_costs_income_vat_set said = {.state = MONEY_COSTS_INCOME_VAT_IS_SET};
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0])) return;
    if (work->back) {
        costs_ask_vat_back(work);
        return;
    }
    costs_ask_date(work, "from", &said.since_day);
    read_part(work, "bar_vat", MONEY_COSTS_INCOME_BAR, &said);
    read_part(work, "door_vat", MONEY_COSTS_INCOME_DOOR, &said);
    read_part(work, "other", MONEY_COSTS_INCOME_OTHER, &said);
    if (args_failing(work->input->reader)) return;
    if (said.said == 0) {
        args_fail(work->input->reader, "give at least one of bar_vat, door_vat or other (percent contained, 0 for none).");
        return;
    }
    apply(work, said);
}
