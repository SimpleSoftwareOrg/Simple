#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/costs_month/tests/costs_month_kit.h"

enum { FUZZ_LINES = 4, FUZZ_EVENTS = 10, FUZZ_DAYS = 34 };

typedef struct feed {
    const uint8_t *bytes;
    size_t left;
} feed;

typedef struct drawn {
    uint32_t line;
    uint8_t event;
    uint8_t part;
    int32_t day;
} drawn;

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
    return KIT_JANUARY + take(from) % FUZZ_DAYS - 1;
}

static void one_line(feed *from) {
    uint8_t how = take(from) % 6 + 1;
    if (kit_book.n_lines < FUZZ_LINES) (void)costs_night_kit_line(how, take(from) % 4 + 1);
}

static void one_said(feed *from, const drawn *chosen, uint8_t which) {
    kit_said given = {.line = chosen->line, .day = chosen->day, .event = chosen->event, .part = chosen->part};
    if (which == 1 && kit_book.n_entries < 24) {
        given.state = take(from) % 3 + 1;
        given.cents = take(from) * 7;
        (void)kit_entry(given);
    } else if (which == 2 && kit_book.n_bills < 12) {
        given.cents = take_wild(from);
        (void)kit_bill(given);
    } else if (which == 3 && kit_book.n_rates < 16) {
        (void)kit_rate(chosen->line, take(from) * 100, (take(from) * 40) & UINT16_MAX);
    }
}

static void one_change(feed *from, const drawn *chosen, uint8_t which) {
    if (which == 4 && kit_book.n_income < 8) (void)kit_vat((take(from) * 40) & UINT16_MAX, 0, take(from) % 8);
    else if (which == 5 && take(from) % 2 == 0) kit_cancel(chosen->event);
    else if (which == 5) kit_drop(chosen->event);
    else if (which == 6 && kit_sales_state.n_nights == 0) kit_sales(chosen->day, take_wild(from), take_wild(from), take_wild(from));
    else if (which == 7) kit_move(chosen->event, chosen->day);
}

static void one_fact(feed *from) {
    uint8_t which = take(from) % 8;
    drawn chosen = {.line = 1};
    if (kit_book.n_lines != 0) chosen.line = take(from) % kit_book.n_lines + 1;
    chosen.event = take(from) % 4;
    chosen.part = take(from) % 3;
    chosen.day = take_day(from);
    if (which == 0) one_line(from);
    else if (which < 4) one_said(from, &chosen, which);
    else one_change(from, &chosen, which);
}

static bool nights_add_up(const costs_month *month, int64_t *sum) {
    bool wrapped = false;
    for (uint32_t index = 0; index < month->n_nights; index++) {
        require(index == 0 || month->night[index].day < month->night[index - 1].day);
        wrapped |= __builtin_add_overflow(*sum, month->night[index].cost_cents, sum);
    }
    return !wrapped;
}

static bool rows_add_up(const costs_month *month, int64_t *sum) {
    bool wrapped = false;
    for (uint32_t index = 0; index < month->n_rows; index++)
        wrapped |= __builtin_add_overflow(*sum, month->row[index].cents, sum);
    return !wrapped;
}

static void require_not_final(const costs_month *month) {
    bool gap = (month->gaps & COSTS_MONTH_GAP_NOT_FINAL) != 0;
    require(month->n_not_final <= month->n_nights && (month->n_not_final != 0) == gap);
}

static void require_answer(const costs_month *month) {
    int64_t nights = 0;
    int64_t rows = 0;
    bool whole;
    require(month->n_nights <= COSTS_MONTH_NIGHTS_CAP && month->n_rows <= COSTS_LINES_CAP);
    require_not_final(month);
    require(month->n_below <= COSTS_LINES_CAP && month->n_incomplete <= month->n_nights);
    whole = nights_add_up(month, &nights);
    whole = rows_add_up(month, &rows) && whole;
    if (month->sums_known) require(whole && month->night_cents == nights && month->month_cents == rows);
    require(month->left_known == (month->net_known && month->sums_known && month->begun && month->has_lines));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static costs_month first;
    feed from = {.bytes = data, .left = size};
    int32_t tonight;
    uint8_t events;
    kit_month_reset();
    tonight = take_day(&from);
    kit_goods.known = take(&from) % 4 != 0;
    kit_goods.net_cents = take_wild(&from);
    events = take(&from) % FUZZ_EVENTS;
    for (uint8_t number = 1; number <= events; number++) {
        int32_t day = take_day(&from);
        kit_event(number, day, take(&from) % 3);
    }
    while (from.left != 0) one_fact(&from);
    memcpy(&first, kit_month(KIT_JANUARY, tonight), sizeof first);
    require_answer(&first);
    require(memcmp(&first, kit_month(KIT_JANUARY, tonight), sizeof first) == 0);
    return 0;
}
