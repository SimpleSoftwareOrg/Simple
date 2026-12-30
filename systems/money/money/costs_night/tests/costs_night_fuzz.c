#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/costs_night/tests/costs_night_kit.h"

enum { FUZZ_LINES = 4, FUZZ_EVENTS = 10, FUZZ_PLACES = 16 };

typedef struct feed {
    const uint8_t *bytes;
    size_t left;
} feed;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take(feed *from) {
    if (from->left == 0) return 0;
    from->left--;
    return *from->bytes++;
}

static int64_t take_wild(feed *from) {
    uint8_t kind = take(from);
    if (kind == 255) return INT64_MAX;
    if (kind == 254) return INT64_MIN;
    return ((int64_t)kind - 40) * 97;
}

static int32_t take_day(feed *from) {
    return KIT_DAY + take(from) % 3 - 1;
}

typedef struct drawn {
    uint32_t line;
    uint8_t event;
    uint8_t part;
    uint8_t position;
} drawn;

static void one_setting(feed *from, const drawn *chosen, uint8_t which) {
    if (which == 0 && kit_book.n_lines < FUZZ_LINES) {
        uint8_t how = take(from) % 6 + 1;
        (void)costs_night_kit_line(how, take(from) % 4 + 1);
    } else if (which == 1 && kit_book.n_rates < 24) {
        int64_t cents = take(from) * 100;
        (void)kit_rate(chosen->line, cents, (take(from) * 40) & UINT16_MAX);
    } else if (which == 2 && kit_book.n_positions < 8) (void)kit_position(chosen->line, chosen->position);
}

static void one_said(feed *from, const drawn *chosen, uint8_t which) {
    kit_said given = {.line = chosen->line, .event = chosen->event, .part = chosen->part};
    given.day = take_day(from);
    if (which == 3 && kit_book.n_entries < 24) {
        given.state = take(from) % 3 + 1;
        given.cents = take(from) * 7;
        (void)kit_entry(given);
    } else if (which == 4 && kit_book.n_bills < 12) {
        given.cents = take_wild(from);
        (void)kit_bill(given);
    }
}

static void one_vat(feed *from) {
    uint16_t bar = (take(from) * 40) & UINT16_MAX;
    uint16_t door = (take(from) * 40) & UINT16_MAX;
    if (kit_book.n_income < 8) (void)kit_vat(bar, door, take(from) % 8);
}

static void one_change(feed *from, const drawn *chosen, uint8_t which) {
    if (which == 5) one_vat(from);
    else if (which == 6 && kit_book.n_salaried < 4) kit_salaried(take(from) % 5);
    else if (which == 7) {
        uint32_t person = take(from) % 6;
        kit_shift(chosen->event + 1, chosen->position, person, take(from) * 100 - 100);
    } else if (which == 8 && take(from) % 2 == 0) kit_cancel(chosen->event);
    else if (which == 8) kit_drop(chosen->event);
}

static void one_fact(feed *from) {
    uint8_t which = take(from) % 9;
    drawn chosen = {.line = 1};
    if (kit_book.n_lines != 0) chosen.line = take(from) % kit_book.n_lines + 1;
    chosen.event = take(from) % 4;
    chosen.part = take(from) % 3;
    chosen.position = take(from) % 5;
    if (which < 3) one_setting(from, &chosen, which);
    else if (which < 5) one_said(from, &chosen, which);
    else one_change(from, &chosen, which);
}

static void build(feed *from) {
    uint8_t events = take(from) % FUZZ_EVENTS;
    costs_night_kit_reset();
    for (uint8_t number = 1; number <= events; number++) kit_event(number, take_day(from), take(from) % 3);
    if (take(from) % 4 != 0) {
        int64_t bar = take_wild(from);
        int64_t door = take_wild(from);
        kit_sales(KIT_DAY, bar, door, take_wild(from));
    }
    while (from->left != 0) one_fact(from);
}

static void require_rows(const costs_night *night) {
    int64_t sum = 0;
    int64_t below = 0;
    uint32_t unknown = 0;
    bool wrapped = false;
    for (uint32_t index = 0; index < night->n_rows; index++) {
        const costs_night_row *row = &night->row[index];
        int64_t *into = row->below ? &below : &sum;
        require(index == 0 || row->line > night->row[index - 1].line);
        require(row->known == (row->why == COSTS_WHY_NONE));
        wrapped |= __builtin_add_overflow(*into, row->cents, into);
        if (!row->below && !row->known) unknown++;
    }
    require(night->n_unknown == unknown);
    if (!wrapped) require(night->cost_cents == sum && night->below_cents == below);
}

static void require_loose(const costs_night *night) {
    int64_t sum = 0;
    bool unpaid = false;
    require(night->n_loose <= COSTS_NIGHT_LOOSE_CAP);
    if (night->n_loose_unlisted != 0 || (night->reasons & COSTS_NIGHT_LEFT_OVERFLOW) != 0) return;
    for (uint32_t index = 0; index < night->n_loose; index++) {
        sum += night->loose[index].pay_cents;
        unpaid |= night->loose[index].unpaid;
    }
    require(sum == night->loose_pay_cents && unpaid == night->loose_unpaid);
}

static void require_left(const costs_night *night) {
    require_loose(night);
    require(night->left_known == (night->reasons == 0));
    if (!night->left_known) return;
    require(night->n_unknown == 0 && night->n_loose == 0 && night->n_loose_unlisted == 0 &&
            night->income.state == COSTS_NIGHT_SALES_KNOWN);
    require(night->left_cents == night->income.net_cents - night->cost_cents);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static costs_night first;
    feed from = {.bytes = data, .left = size};
    static costs_night_place places[FUZZ_PLACES];
    build(&from);
    memcpy(&first, kit_reckon(KIT_DAY), sizeof first);
    require_rows(&first);
    require_left(&first);
    require(memcmp(&first, kit_reckon(KIT_DAY), sizeof first) == 0);
    for (uint32_t line = 1; line <= kit_book.n_lines; line++) {
        size_t count = kit_places(KIT_DAY, line, places, FUZZ_PLACES);
        require(count == 0 || costs_night_kit_row(&first, line)->places == count);
    }
    return 0;
}
