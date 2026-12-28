#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/costs_rules/costs_rules.h"

static uint32_t stored(const costs_book *book) {
    return book->n_entries < COSTS_ENTRIES_CAP ? book->n_entries : COSTS_ENTRIES_CAP;
}

uint32_t costs_entry_last(const costs_book *book) {
    return stored(book) == 0 ? 0 : book->entry[stored(book) - 1].said.fact;
}

uint32_t costs_entry_newest(const costs_book *book, uint32_t line) {
    for (uint32_t index = stored(book); index > 0; index--) {
        if (book->entry[index - 1].said.line == line) return book->entry[index - 1].said.fact;
    }
    return 0;
}

const costs_entry *costs_entry_living(const costs_book *book, uint32_t line, uint32_t fact) {
    const costs_entry *found = NULL;
    for (uint32_t index = 0; index < stored(book); index++) {
        const money_costs_entry_set *said = &book->entry[index].said;
        if (said->line != line) continue;
        if (said->fact == fact) found = &book->entry[index];
        else if (said->replaces == fact) return NULL;
    }
    if (found == NULL || found->said.state == MONEY_COSTS_ENTRY_TAKEN_BACK) return NULL;
    return found;
}

static bool at_place(const money_costs_entry_set *said, const costs_place *place) {
    if (said->line != place->line || said->part != place->part) return false;
    if (!costs_same_id(said->event, place->event)) return false;
    return !costs_no_id(said->event) || said->day == place->day;
}

uint32_t costs_entry_holder(const costs_book *book, const costs_place *place) {
    uint32_t holder = 0;
    for (uint32_t index = 0; index < stored(book); index++) {
        const money_costs_entry_set *said = &book->entry[index].said;
        if (said->line != place->line) continue;
        if (holder != 0 && said->replaces == holder) holder = 0;
        if (said->state != MONEY_COSTS_ENTRY_TAKEN_BACK && at_place(said, place)) holder = said->fact;
    }
    return holder;
}

static bool number_holds(const money_costs_entry_set *said) {
    if (said->has_number > 1 || said->number > MONEY_COSTS_NUMBER_MAX) return false;
    return said->has_number == 1 || said->number == 0;
}

static bool figures_hold(const money_costs_entry_set *said) {
    if (said->state < MONEY_COSTS_ENTRY_ESTIMATED || said->state > MONEY_COSTS_ENTRY_TAKEN_BACK) return false;
    if (said->paid > MONEY_COSTS_PAID_BANK || said->vat > MONEY_COSTS_VAT_MAX) return false;
    if (!number_holds(said) || said->reason_bytes > MONEY_COSTS_REASON_MAX) return false;
    return said->amount_cents >= -MONEY_COSTS_CENTS_MAX && said->amount_cents <= MONEY_COSTS_CENTS_MAX;
}

static uint8_t place_refused(const costs_line *line, const money_costs_entry_set *said) {
    bool per_event = line->how == MONEY_COSTS_PER_PERSON_EVENT;
    if (said->day < MONEY_NIGHT_MIN || said->day > MONEY_NIGHT_MAX) return COSTS_ENTRY_BAD_DAY;
    if (per_event && costs_no_id(said->event)) return COSTS_ENTRY_EVENT_MISSING;
    if (!per_event && !costs_no_id(said->event)) return COSTS_ENTRY_EVENT_UNWANTED;
    if (line->how == MONEY_COSTS_PER_MONTH && !costs_month_start(said->day)) return COSTS_ENTRY_NOT_MONTH_START;
    return COSTS_ENTRY_STANDS;
}

static bool without_figures(const money_costs_entry_set *said) {
    return said->amount_cents == 0 && said->has_number == 0 && said->vat == 0 && said->paid == 0;
}

static costs_place place_of(const money_costs_entry_set *said) {
    costs_place place = {.line = said->line, .day = said->day, .part = said->part};
    for (uint32_t byte = 0; byte < MONEY_COSTS_ID_BYTES; byte++) place.event[byte] = said->event[byte];
    return place;
}

static uint8_t back_refused(const costs_book *book, const money_costs_entry_set *said) {
    const costs_entry *named;
    if (!without_figures(said) || said->replaces == 0) return COSTS_ENTRY_BACK_WITH_FIGURES;
    named = costs_entry_living(book, said->line, said->replaces);
    if (named == NULL) return COSTS_ENTRY_NOT_LIVING;
    if (named->said.day != said->day || named->said.part != said->part || !costs_same_id(named->said.event, said->event))
        return COSTS_ENTRY_BACK_ELSEWHERE;
    return COSTS_ENTRY_STANDS;
}

static uint8_t new_refused(const costs_book *book, const money_costs_entry_set *said) {
    costs_place place = place_of(said);
    uint32_t holder;
    uint32_t bill = 0;
    if (said->replaces != 0 && costs_entry_living(book, said->line, said->replaces) == NULL) return COSTS_ENTRY_NOT_LIVING;
    holder = costs_entry_holder(book, &place);
    if (holder != 0 && holder != said->replaces) return COSTS_ENTRY_PLACE_TAKEN;
    return costs_billed(book, &place, &bill) != NULL ? COSTS_ENTRY_BILLED : COSTS_ENTRY_STANDS;
}

static bool numbered(const costs_book *book, const money_costs_entry_set *said) {
    return said->fact > costs_entry_last(book) && said->fact <= MONEY_COSTS_FACT_MAX;
}

uint8_t costs_entry_refused(const costs_book *book, const money_costs_entry_set *said) {
    uint8_t why;
    if (!numbered(book, said)) return COSTS_ENTRY_NOT_NUMBERED;
    if (said->line == 0 || said->line > book->n_lines || said->line > COSTS_LINES_CAP) return COSTS_ENTRY_NO_LINE;
    if (!figures_hold(said)) return COSTS_ENTRY_BAD_FIGURES;
    why = place_refused(&book->line[said->line - 1], said);
    if (why != COSTS_ENTRY_STANDS) return why;
    why = said->state == MONEY_COSTS_ENTRY_TAKEN_BACK ? back_refused(book, said) : new_refused(book, said);
    if (why != COSTS_ENTRY_STANDS) return why;
    return book->n_entries >= COSTS_ENTRIES_CAP ? COSTS_ENTRY_FULL : COSTS_ENTRY_STANDS;
}
