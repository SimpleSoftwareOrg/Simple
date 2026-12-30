#ifndef SYSTEMS_MONEY_MONEY_COSTS_MONTH_COSTS_MONTH_H
#define SYSTEMS_MONEY_MONEY_COSTS_MONTH_COSTS_MONTH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_night/costs_night.h"

enum { COSTS_MONTH_NIGHTS_CAP = 31, COSTS_MONTH_PLACES_CAP = COSTS_NIGHT_SHIFTS_CAP + COSTS_NIGHT_EVENTS_CAP };
enum {
    COSTS_MONTH_GAP_NO_SALES = 1,
    COSTS_MONTH_GAP_NO_VAT = 2,
    COSTS_MONTH_GAP_NIGHT_COST = 4,
    COSTS_MONTH_GAP_MONTH_COST = 8,
    COSTS_MONTH_GAP_GOODS = 16,
    COSTS_MONTH_GAP_LIMIT = 32,
    COSTS_MONTH_GAP_OVERFLOW = 64, COSTS_MONTH_GAP_NOT_FINAL = 128
};

typedef struct costs_month_goods {
    int64_t net_cents;
    uint32_t units_sold;
    uint32_t units_covered;
    uint32_t nights_without;
    uint32_t items_without_price;
    uint32_t products_without_recipe;
    bool known;
} costs_month_goods;

typedef struct costs_month_input {
    const costs_book *book;
    const money_venue_venue *venue;
    const money_sales_shared_sales *sales;
    costs_month_goods goods;
    int32_t first;
    int32_t tonight;
} costs_month_input;

typedef struct costs_month_said {
    uint8_t line[COSTS_LINES_CAP];
    bool replaced[COSTS_ENTRIES_CAP];
} costs_month_said;

typedef struct costs_month_scratch {
    costs_month_said said;
    costs_picked picked;
    costs_night_scratch gathered;
    costs_night reckoned;
    costs_night_place place[COSTS_MONTH_PLACES_CAP];
} costs_month_scratch;

typedef struct costs_month_night {
    int64_t gross_cents;
    int64_t net_cents;
    int64_t cost_cents;
    int64_t left_cents;
    int32_t day;
    uint32_t missing;
    uint8_t reasons;
    uint8_t income_state;
    bool left_known;
    bool estimated;
    bool took_place;
    bool final;
    uint8_t reserved[2];
} costs_month_night;

typedef struct costs_month_below {
    int64_t cents;
    uint32_t line;
    bool known;
    bool estimated;
} costs_month_below;

typedef struct costs_month {
    costs_month_night night[COSTS_MONTH_NIGHTS_CAP];
    costs_night_row row[COSTS_LINES_CAP];
    costs_month_below below[COSTS_LINES_CAP];
    costs_month_goods goods;
    int64_t gross_cents;
    int64_t net_cents;
    int64_t tip_cents;
    int64_t night_cents;
    int64_t month_cents;
    int64_t left_cents;
    int64_t ahead_cents;
    int64_t ahead_below_cents;
    uint32_t n_nights;
    uint32_t n_rows;
    uint32_t n_below;
    uint32_t n_with_income;
    uint32_t n_incomplete;
    uint32_t n_to_come;
    uint32_t n_unknown_rows;
    uint32_t n_not_final;
    uint32_t n_tips_known;
    uint32_t n_tips_unknown;
    uint16_t gaps;
    bool net_known;
    bool sums_known;
    bool left_known;
    bool estimated;
    bool open;
    bool begun;
    bool has_lines;
} costs_month;

__attribute__((warn_unused_result)) bool costs_month_goods_whole(const costs_month_goods *goods);
void costs_month_reckon(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out);

#endif
