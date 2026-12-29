#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_REPORT_TESTS_SUPPLY_REPORT_BENCH_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_REPORT_TESTS_SUPPLY_REPORT_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/supply/supply_keep/supply_keep.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"
#include "systems/trade/supply/supply_report/supply_report.h"
#include "systems/trade/supply/supply_staff/supply_staff.h"

enum { REPORT_BENCH_NIGHT = 20820, REPORT_BENCH_GIN = 201, REPORT_BENCH_TONIC = 202, REPORT_BENCH_LEMON = 402 };

typedef struct report_bench_article {
    const char *code;
    const char *name;
    uint32_t stock;
    uint8_t unit;
    uint8_t reserved[3];
    int32_t pack_milli;
} report_bench_article;

typedef struct report_bench_answer {
    char text[32769];
    bool is_error;
    bool replied;
    uint8_t reserved[6];
} report_bench_answer;

void report_bench_reset(void);
void report_bench_read_count(uint32_t count);
__attribute__((warn_unused_result)) supply_book *report_bench_supply(void);
__attribute__((warn_unused_result)) supply_staff_book *report_bench_staff(void);
__attribute__((warn_unused_result)) supply_nights_book *report_bench_nights(void);

void report_bench_supplier(const char *eik, const char *name);
void report_bench_article_add(uint32_t supplier, const report_bench_article *article);
void report_bench_price(uint32_t supplier, uint32_t article, int32_t effective, int32_t cents);
void report_bench_shift(int32_t night, uint8_t slot, int32_t pay_cents);
__attribute__((warn_unused_result)) supply_night *report_bench_night(int32_t night, int64_t gross_cents, int64_t entries_milli);
void report_bench_drain(int32_t night, uint32_t stock, uint8_t unit, int64_t amount_milli);
void report_bench_bar(void);

__attribute__((warn_unused_result)) const report_bench_answer *report_bench_ask_as(uint8_t caller, uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) const report_bench_answer *report_bench_ask(uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) bool report_bench_answer_is(uint16_t tool, const char *arguments, const char *text);
__attribute__((warn_unused_result)) bool report_bench_refused_is(uint16_t tool, const char *arguments, const char *text);
__attribute__((warn_unused_result)) bool report_bench_silent_as(uint8_t caller, uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) bool report_bench_silent(uint16_t tool, const char *arguments);

#endif
