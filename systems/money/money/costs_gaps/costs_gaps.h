#ifndef SYSTEMS_MONEY_MONEY_COSTS_GAPS_COSTS_GAPS_H
#define SYSTEMS_MONEY_MONEY_COSTS_GAPS_COSTS_GAPS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/money/costs_month/costs_month.h"

enum { COSTS_GAPS_MAX = 64, COSTS_GAPS_SAVE_MAX = 24, COSTS_GAP_LINES_MAX = 8, COSTS_GAP_KEY_BYTES = 16 };
enum { COSTS_GAP_CREW = 1, COSTS_GAP_LINE, COSTS_GAP_BILL, COSTS_GAP_NIGHT };

typedef struct costs_gap {
    int64_t each_cents;
    uint64_t each_number;
    uint32_t nights;
    uint32_t entries;
    uint32_t line[COSTS_GAP_LINES_MAX];
    int32_t since_day;
    uint8_t kind, n_lines;
    bool suggested;
    bool vat_known;
    bool priced;
    char key[COSTS_GAP_KEY_BYTES];
} costs_gap;

typedef struct costs_gaps {
    costs_gap gap[COSTS_GAPS_MAX];
    uint32_t count;
    uint32_t left_out;
} costs_gaps;

enum { COSTS_FIT_FROM_NONE = 0, COSTS_FIT_FROM_STANDING, COSTS_FIT_FROM_LATER, COSTS_FIT_FROM_BEFORE };

typedef struct costs_fit_rate {
    int64_t amount;
    int32_t since_day;
    uint32_t fact;
    uint16_t vat;
    uint8_t paid;
    uint8_t from;
    bool estimated;
    bool two_amount;
    bool two_vat;
    bool two_paid;
} costs_fit_rate;

typedef struct costs_fit_usual {
    uint32_t number;
    int32_t since_day;
    uint32_t fact;
    uint8_t from;
    bool said;
} costs_fit_usual;

typedef struct costs_fit_ask {
    const costs_book *book;
    const money_venue_venue *venue;
    const uint8_t *only_event;
    uint32_t line;
    int32_t day;
    int32_t month_last;
} costs_fit_ask;

typedef struct costs_fit_result {
    costs_fit_rate rate;
    costs_fit_usual usual;
} costs_fit_result;

typedef struct costs_fit_suggestion {
    int64_t cents;
    uint64_t number;
    int32_t since_day;
    bool known;
    uint8_t reserved[3];
} costs_fit_suggestion;

void costs_gaps_find(const costs_month_input *input, costs_month_scratch *scratch, costs_gaps *out);
void costs_gaps_find_nights(const costs_month_input *input, costs_month_scratch *scratch, costs_gaps *out);
__attribute__((warn_unused_result)) const costs_gap *costs_gaps_named(const costs_gaps *gaps, core_str_t key);
__attribute__((warn_unused_result)) costs_fit_result costs_gaps_fit(const costs_fit_ask *ask);
__attribute__((warn_unused_result)) costs_fit_suggestion costs_gaps_suggest(const costs_fit_ask *ask);
__attribute__((warn_unused_result)) bool costs_gaps_priced(const costs_fit_ask *ask);
__attribute__((warn_unused_result)) bool costs_gaps_all_rates_zero_vat(const costs_book *book, uint32_t line);
__attribute__((warn_unused_result)) bool costs_gaps_vat_of(const costs_fit_ask *ask, uint16_t *vat, uint8_t *paid);
__attribute__((warn_unused_result)) bool costs_gaps_event_missing(const costs_night_input *input,
                                                                  costs_month_scratch *scratch,
                                                                  uint32_t line);

#endif
