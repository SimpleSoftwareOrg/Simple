#ifndef SYSTEMS_MONEY_MONEY_COSTS_NIGHT_COSTS_NIGHT_H
#define SYSTEMS_MONEY_MONEY_COSTS_NIGHT_COSTS_NIGHT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    COSTS_NIGHT_EVENTS_CAP = 8,
    COSTS_NIGHT_SHIFTS_CAP = COSTS_PERSONS_CAP,
    COSTS_NIGHT_LOOSE_CAP = MONEY_VENUE_POSITIONS_CAP
};

enum { COSTS_NIGHT_BAR = 0, COSTS_NIGHT_DOOR, COSTS_NIGHT_OTHER, COSTS_NIGHT_TILLS };
enum { COSTS_NIGHT_SALES_ABSENT = 0, COSTS_NIGHT_SALES_NO_VAT, COSTS_NIGHT_SALES_KNOWN };
enum { COSTS_NIGHT_FROM_SEVERAL = COSTS_FROM_UNKNOWN + 1 };
enum { COSTS_NIGHT_WHY_LIMIT = COSTS_WHY_TWO_RATES + 1, COSTS_NIGHT_WHY_OVERFLOW };
enum { COSTS_NIGHT_FLAG_LEFT_OUT = 16 };
enum {
    COSTS_NIGHT_LEFT_NO_SALES = 1,
    COSTS_NIGHT_LEFT_NO_VAT = 2,
    COSTS_NIGHT_LEFT_UNKNOWN_ROW = 4,
    COSTS_NIGHT_LEFT_LOOSE_SHIFT = 8,
    COSTS_NIGHT_LEFT_LIMIT = 16,
    COSTS_NIGHT_LEFT_OVERFLOW = 32
};

typedef struct costs_night_input {
    const costs_book *book;
    const money_venue_venue *venue;
    const money_sales_shared_sales *sales;
    const costs_picked *picked;
    int32_t day;
    const uint8_t *only_event;
} costs_night_input;

typedef struct costs_night_cursor {
    uint32_t place;
    uint8_t step;
} costs_night_cursor;

typedef struct costs_night_event {
    money_venue_shifts_event held;
    bool cancelled;
} costs_night_event;

typedef struct costs_night_scratch {
    costs_event events[COSTS_NIGHT_EVENTS_CAP];
    bool cancelled[COSTS_NIGHT_EVENTS_CAP];
    costs_shift shifts[COSTS_NIGHT_SHIFTS_CAP];
    costs_shift alone[MONEY_VENUE_PER_EVENT];
    costs_night_event met;
    money_venue_shifts_shift view[MONEY_VENUE_PER_EVENT];
    uint32_t n_events;
    uint32_t n_live;
    uint32_t n_shifts;
    uint32_t n_live_shifts;
    bool over;
} costs_night_scratch;

typedef struct costs_night_till {
    int64_t gross_cents;
    int64_t net_cents;
    uint16_t vat;
    bool net_known;
} costs_night_till;

typedef struct costs_night_income {
    costs_night_till till[COSTS_NIGHT_TILLS];
    int64_t gross_cents;
    int64_t net_cents;
    int64_t tip_cents;
    uint8_t state;
} costs_night_income;

typedef struct costs_night_row {
    int64_t cents;
    int64_t entered_cents;
    int64_t vat_cents;
    uint64_t number;
    uint32_t line;
    uint32_t places;
    uint8_t how;
    uint8_t from;
    uint8_t why;
    uint8_t flags;
    bool known;
    bool estimated;
    bool below;
} costs_night_row;

typedef struct costs_night_loose {
    int64_t pay_cents;
    uint32_t persons;
    uint8_t position;
    bool unpaid;
} costs_night_loose;

typedef struct costs_night {
    costs_night_income income;
    costs_night_row row[COSTS_LINES_CAP];
    costs_night_loose loose[COSTS_NIGHT_LOOSE_CAP];
    int64_t cost_cents;
    int64_t below_cents;
    int64_t left_cents;
    int64_t loose_pay_cents;
    uint32_t n_rows;
    uint32_t n_loose;
    uint32_t n_loose_unlisted;
    uint32_t n_unknown;
    uint32_t n_estimated;
    uint32_t n_below_unknown;
    uint8_t reasons;
    bool cost_known;
    bool below_known;
    bool left_known;
    bool loose_unpaid;
    bool has_lines;
} costs_night;

typedef struct costs_night_place {
    uint8_t event[MONEY_COSTS_ID_BYTES];
    costs_source source;
    uint8_t part;
} costs_night_place;

typedef struct costs_night_list {
    costs_night_place *place;
    size_t cap;
} costs_night_list;

void costs_night_pick(const costs_book *book, int32_t day, costs_picked *picked);
__attribute__((warn_unused_result)) bool costs_night_took_place(const costs_night_input *input,
                                                                const costs_night_scratch *gathered);
__attribute__((warn_unused_result)) bool costs_night_day_open(const costs_night_input *input,
                                                              const costs_night_scratch *gathered);
__attribute__((warn_unused_result)) bool costs_night_next_event(const money_venue_venue *venue, int32_t day, costs_night_cursor *cursor,
                                                               costs_night_event *out);
void costs_night_gather(const costs_night_input *input, costs_night_scratch *scratch);
void costs_night_reckon(const costs_night_input *input, costs_night_scratch *scratch, costs_night *out);
__attribute__((warn_unused_result)) bool costs_night_month_row(const costs_night_input *input, uint32_t line, costs_night_row *row);
__attribute__((warn_unused_result)) size_t costs_night_places(const costs_night_input *input, costs_night_scratch *scratch, uint32_t line,
                                                              costs_night_list *list);

#endif
