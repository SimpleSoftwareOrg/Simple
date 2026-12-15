#ifndef SYSTEMS_TRADE_MIX_MIX_ATTEND_TESTS_MIX_ATTEND_BENCH_H
#define SYSTEMS_TRADE_MIX_MIX_ATTEND_TESTS_MIX_ATTEND_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/mix/mix_attend/mix_attend.h"
#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"

enum { NIGHT = 20462, ENTRY_GROUP = 20, BEER = 10, SPIRITS = 11, EARLY = 701, LATE = 702, GUEST = 703, LAGER = 501, RUM = 502 };

typedef struct attend_answer {
    bool replied;
    bool is_error;
    bool entries_sent;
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
const mix_attend_book *attend_entries(void);
const mix_attend_book *attend_entries_after(void);

#endif
