#ifndef SYSTEMS_MONEY_MONEY_COSTS_WORDS_COSTS_WORDS_H
#define SYSTEMS_MONEY_MONEY_COSTS_WORDS_COSTS_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { COSTS_WORDS_ANSWER_MAX = 4096, COSTS_WORDS_MATCHES_MAX = COSTS_LINES_CAP };

typedef struct costs_words_from {
    const costs_book *book;
    const money_venue_venue *venue;
    int32_t day;
    uint32_t line;
    uint32_t offset;
} costs_words_from;

__attribute__((warn_unused_result)) core_str_t costs_words_stored(const char *place, size_t room);
__attribute__((warn_unused_result)) bool costs_words_same(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) core_str_t costs_words_name(const costs_book *book, uint32_t line);
__attribute__((warn_unused_result)) uint32_t costs_words_find(const costs_book *book, core_str_t name, uint32_t matches[COSTS_WORDS_MATCHES_MAX]);
void costs_words_text(core_buf_t *text, const char *words);
void costs_words_number(core_buf_t *text, uint64_t number);
void costs_words_cents(core_buf_t *text, int64_t cents);
void costs_words_percent(core_buf_t *text, uint32_t hundredths);
void costs_words_quarters(core_buf_t *text, uint32_t quarters);
void costs_words_day(core_buf_t *text, int32_t day);
void costs_words_long_day(core_buf_t *text, int32_t day);
void costs_words_weekdays(core_buf_t *text, uint8_t days);
void costs_words_paid(core_buf_t *text, uint8_t paid);
__attribute__((warn_unused_result)) const char *costs_words_how(uint8_t how);
__attribute__((warn_unused_result)) const char *costs_words_result(uint8_t result);
void costs_words_kind(core_buf_t *text, const money_venue_venue *venue, const uint8_t series[MONEY_COSTS_ID_BYTES]);
void costs_words_change(core_buf_t *text, const costs_book *book, uint32_t fact);
void costs_words_list(core_buf_t *text, const costs_words_from *from);
void costs_words_kind_name(core_buf_t *text, const money_venue_venue *venue, const uint8_t series[MONEY_COSTS_ID_BYTES]);
void costs_words_rate_fact(core_buf_t *text, uint8_t how, const money_costs_rate_set *rate);
void costs_words_usual_fact(core_buf_t *text, const money_costs_usual_set *usual);
void costs_words_vat_fact(core_buf_t *text, const money_costs_income_vat_set *said);
void costs_words_rate_afterwards(core_buf_t *text, const costs_words_from *from, const money_costs_rate_set *extra);
void costs_words_usual_afterwards(core_buf_t *text, const costs_words_from *from, const money_costs_usual_set *extra);
void costs_words_vat_afterwards(core_buf_t *text, const costs_words_from *from, const money_costs_income_vat_set *extra);

#endif
