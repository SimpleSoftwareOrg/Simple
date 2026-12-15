#ifndef SYSTEMS_TRADE_MIX_MIX_ATTEND_TESTS_MIX_ATTEND_BENCH_H
#define SYSTEMS_TRADE_MIX_MIX_ATTEND_TESTS_MIX_ATTEND_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/mix/mix_attend/mix_attend.h"
#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"

enum { NIGHT = 20462, ENTRY_GROUP = 20, BEER = 10, SPIRITS = 11, EARLY = 701, LATE = 702, GUEST = 703, LAGER = 501, RUM = 502 };

typedef struct attend_answer {
    bool replied;
    bool is_error;
    bool entries_sent;
    bool scheme_sent;
    uint32_t outputs;
    mix_entries_set entries;
    const char *text;
} attend_answer;

typedef struct attend_receipt {
    uint32_t receipt;
    int32_t night;
    int32_t minutes_after_noon;
    uint8_t reg;
    uint8_t status;
    uint8_t count;
    const mix_kit_line *lines;
} attend_receipt;

mix_sales_book *attend_menu(const char *entry_category);
mix_sales_book *attend_night(const char *entry_category);
void attend_sell(const attend_receipt *receipt);
bool attend_reset(const mix_sales_book *book);
bool attend_fold_entries(const mix_entries_set *event, int64_t time_us);
attend_answer attend_ask(uint16_t tool, uint8_t caller, const char *args);
bool attend_event(uint8_t event, uint8_t series, int32_t night, const char *name);
bool attend_scheme(uint8_t series, int32_t night, int32_t from_night, const mix_scheme_row rows[2]);
bool attend_fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
bool attend_fold_outputs(void);
const mix_scheme_book *attend_schemes(void);
const mix_attend_book *attend_entries(void);
const mix_attend_book *attend_entries_after(void);

#endif
