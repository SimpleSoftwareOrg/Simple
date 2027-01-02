#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/costs/tests/costs_kit.h"

enum { FUZZ_PAYLOAD = 2304, FUZZ_HEADER = 3, FUZZ_FOLDS = 9, FUZZ_LINES = 3, FUZZ_PARTS = 3, FUZZ_DAYS = 4 };

static costs_book book;
static unsigned char payload[FUZZ_PAYLOAD];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void steer_person(void) {
    uint32_t none = 0;
    uint32_t whom = (payload[16] & 1u) != 0 ? 9u : 11u;
    memcpy(payload + offsetof(money_costs_person_set, line), &none, sizeof none);
    memcpy(payload + offsetof(money_costs_person_set, whom), &whom, sizeof whom);
    payload[offsetof(money_costs_person_set, state)] &= 3u;
}

static void steer_day(void) {
    int32_t day = KIT_THURSDAY + (int32_t)(payload[8] & 3u);
    payload[offsetof(money_costs_day_set, state)] &= 3u;
    memcpy(payload + offsetof(money_costs_day_set, day), &day, sizeof day);
    if ((payload[13] & 1u) == 0u) memset(payload + offsetof(money_costs_day_set, reserved), 0, 3);
}

static void steer(uint8_t which) {
    uint32_t fact = book.last_fact + 1;
    uint32_t line = which == 0 ? book.n_lines + 1 : (uint32_t)payload[4] % FUZZ_LINES + 1;
    memcpy(payload, &fact, sizeof fact);
    memcpy(payload + sizeof fact, &line, sizeof line);
    if (which == 6) steer_person();
    if (which == 8) steer_day();
}

static size_t apply_one(const uint8_t *data, size_t size) {
    uint8_t which = data[0] % FUZZ_FOLDS;
    const ev_fold *fold = &costs_module.selectors[0].folds[which];
    size_t length = (size_t)data[1] | ((size_t)data[2] << 8);
    ev_head head = {.kind = fold->kind};
    if (length > size - FUZZ_HEADER) length = size - FUZZ_HEADER;
    if (length > FUZZ_PAYLOAD) length = FUZZ_PAYLOAD;
    if (length < fold->least || fold->entry->tail == EV_TAIL_NONE) length = fold->least;
    memset(payload, 0, sizeof payload);
    memcpy(payload, data + FUZZ_HEADER, length < size - FUZZ_HEADER ? length : size - FUZZ_HEADER);
    if ((data[0] & 0x80) != 0) steer(which);
    head.len = (uint32_t)length;
    fold->fold(&book, &head, payload);
    return FUZZ_HEADER + (length < size - FUZZ_HEADER ? length : size - FUZZ_HEADER);
}

static void require_counts(void) {
    require(book.n_lines <= COSTS_LINES_CAP && book.n_positions <= COSTS_POSITIONS_CAP && book.n_rates <= COSTS_RATES_CAP);
    require(book.n_income <= COSTS_INCOME_CAP && book.n_salaried <= COSTS_SALARIED_CAP && book.n_days <= COSTS_DAYS_CAP);
    require(book.n_usual <= COSTS_USUAL_CAP && book.n_entries <= COSTS_ENTRIES_CAP && book.n_bills <= COSTS_BILLS_CAP);
}

static void require_shape(const costs_place *place, const costs_source *source) {
    require(source->from <= COSTS_FROM_UNKNOWN);
    require(place->part == 0 || source->from <= COSTS_FROM_ENTRY);
    require(source->from != COSTS_FROM_UNKNOWN || (source->why != COSTS_WHY_NONE && !source->counted));
}

static bool month_has_a_sum(const costs_place *place, const costs_around *around) {
    costs_when when = {.day = place->day};
    if (place->part != 0 || around->gone || place->line == 0 || place->line > book.n_lines) return false;
    if (book.line[place->line - 1].how != MONEY_COSTS_PER_MONTH || costs_comes_once(&book, place->line)) return false;
    if (costs_other_part(&book, place) || !costs_rate_reaches(&book, place->line, &when)) return false;
    return costs_rate_for(&book, place->line, &when).kind == COSTS_RATE_AMOUNT;
}

static bool said_from(uint8_t from) {
    return from == COSTS_FROM_BILL || from == COSTS_FROM_ENTRY;
}

static void require_said(const costs_place *place, const costs_source *source) {
    uint32_t fact = 0;
    const money_costs_bill_row *row = costs_billed(&book, place, &fact);
    const costs_entry *entry = costs_entered(&book, place);
    if (place->line > book.n_lines) return;
    require((source->from == COSTS_FROM_BILL) == (row != NULL));
    require(source->from != COSTS_FROM_BILL || (source->cents == row->cents && source->vat_cents == 0));
    require(row != NULL || (source->from == COSTS_FROM_ENTRY) == (entry != NULL));
    require(source->from != COSTS_FROM_ENTRY || source->cents + source->vat_cents == entry->said.amount_cents);
}

static void require_answer(const costs_place *place, const costs_around *around, const costs_source *source) {
    require(!costs_comes_once(&book, place->line) || source->from <= COSTS_FROM_ENTRY);
    require(!month_has_a_sum(place, around) || said_from(source->from) || source->from == COSTS_FROM_RATE);
}

static void require_picked(const costs_place *place, const costs_around *around, const costs_source *source) {
    static costs_picked picked;
    static costs_around with;
    costs_source again;
    with = *around;
    costs_pick(&book, place->day, place->day, &picked);
    with.picked = &picked;
    again = costs_source_of(&book, place, &with);
    require(again.from == source->from && again.cents == source->cents && again.why == source->why);
    require(again.flags == source->flags && again.counted == source->counted);
}

static void require_source(const costs_place *place, const costs_around *around) {
    costs_source first = costs_source_of(&book, place, around);
    costs_source second = costs_source_of(&book, place, around);
    require(first.from == second.from && first.cents == second.cents && first.why == second.why);
    require((first.cents >= 0 || first.vat_cents <= 0) && (first.cents <= 0 || first.vat_cents >= 0));
    require_shape(place, &first);
    require_said(place, &first);
    require_picked(place, around, &first);
    require_answer(place, around, &first);
}

static void require_places(void) {
    static const int32_t days[FUZZ_DAYS] = {MONEY_NIGHT_MIN, KIT_THURSDAY, KIT_FRIDAY, MONEY_NIGHT_MAX};
    static kit_night night;
    kit_night_clear(&night);
    kit_night_event(&night, 1, 2);
    kit_night_shift(&night, 1, 9, INT64_MAX);
    kit_night_shift(&night, 1, 11, 500);
    for (uint32_t index = 0; index < FUZZ_LINES * FUZZ_PARTS * FUZZ_DAYS; index++) {
        costs_place place = {.line = index % FUZZ_LINES + 1,
                             .day = days[index / (FUZZ_LINES * FUZZ_PARTS)],
                             .part = (uint8_t)(index / FUZZ_LINES % FUZZ_PARTS)};
        night.around.gone = (index & 1) != 0;
        night.around.door_known = (index & 2) != 0;
        night.around.door_net_cents = (index & 4) != 0 ? INT64_MIN : 100000;
        require(costs_day_said(&book, place.day) <= MONEY_COSTS_DAY_IS_NIGHT);
        require_source(&place, &night.around);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    kit_fresh(&book);
    while (size >= FUZZ_HEADER) {
        size_t used = apply_one(data, size);
        data += used;
        size -= used;
    }
    require_counts();
    require_places();
    return 0;
}
