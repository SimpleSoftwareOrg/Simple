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
    bool free_sent;
    uint32_t outputs;
    mix_entries_set entries;
    mix_free_set free_event;
    const char *free_reason;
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

__attribute__((warn_unused_result)) mix_sales_book *attend_menu(const char *entry_category);
__attribute__((warn_unused_result)) mix_sales_book *attend_night(const char *entry_category);
void attend_sell(const attend_receipt *receipt);
__attribute__((warn_unused_result)) bool attend_reset(const mix_sales_book *book);
__attribute__((warn_unused_result)) bool attend_fold_entries(const mix_entries_set *event, int64_t time_us);
__attribute__((warn_unused_result)) attend_answer attend_ask(uint16_t tool, uint8_t caller, const char *args);
__attribute__((warn_unused_result)) attend_answer attend_ask_at(uint16_t tool, uint8_t caller, const char *args, int64_t time_us);
__attribute__((warn_unused_result)) attend_answer attend_ask_scheme(uint16_t tool, uint8_t caller, const char *args);
__attribute__((warn_unused_result)) bool attend_event(uint8_t event, uint8_t series, int32_t night, const char *name);
__attribute__((warn_unused_result)) bool attend_scheme(uint8_t series, int32_t night, int32_t from_night, const mix_scheme_row rows[2]);
__attribute__((warn_unused_result)) bool attend_fold_free(const mix_free_set *event, const char *reason, int64_t time_us);
__attribute__((warn_unused_result)) bool attend_fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
__attribute__((warn_unused_result)) bool attend_fold_outputs(void);
__attribute__((warn_unused_result)) const mix_scheme_book *attend_schemes(void);
__attribute__((warn_unused_result)) const mix_free_book *attend_free(void);
__attribute__((warn_unused_result)) const mix_attend_book *attend_entries(void);
__attribute__((warn_unused_result)) const mix_attend_book *attend_entries_after(void);

#endif
