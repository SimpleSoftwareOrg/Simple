#ifndef SYSTEMS_TRADE_MIX_MIX_BACKFILL_TESTS_MIX_BACKFILL_BENCH_H
#define SYSTEMS_TRADE_MIX_MIX_BACKFILL_TESTS_MIX_BACKFILL_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/mix_backfill/mix_backfill.h"

typedef struct backfill_answer {
    bool replied;
    bool is_error;
    bool wanted_sent;
    uint32_t outputs;
    mix_backfill_wanted wanted;
    const char *text;
} backfill_answer;

bool backfill_reset(void);
backfill_answer backfill_ask(uint16_t tool, uint8_t caller, const char *args, int64_t time_us);
const mix_backfill_book *backfill_book_after(void);
const mix_backfill_book *backfill_book(void);
bool backfill_fold_wanted(int32_t from_night, int32_t to_night, int64_t time_us);
int32_t backfill_night(const char *date);
int64_t backfill_noon_us(const char *date);

#endif
