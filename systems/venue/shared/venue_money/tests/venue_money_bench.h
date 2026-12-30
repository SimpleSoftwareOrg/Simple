#ifndef SYSTEMS_VENUE_SHARED_VENUE_MONEY_TESTS_VENUE_MONEY_BENCH_H
#define SYSTEMS_VENUE_SHARED_VENUE_MONEY_TESTS_VENUE_MONEY_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/shared/venue_money/venue_money.h"

typedef struct venue_money_bench_given_figures {
    int32_t night;
    uint8_t source;
    uint8_t final;
    uint16_t seed;
} venue_money_bench_given_figures;

typedef struct venue_money_bench_given_device {
    uint8_t device;
    uint8_t register_kind;
    uint8_t mirror;
    int32_t from_day;
    int32_t to_day;
    const char *label;
} venue_money_bench_given_device;

__attribute__((warn_unused_result)) bool venue_money_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *venue_money_bench_kit(void);
__attribute__((warn_unused_result)) const venue_money_money *venue_money_bench_money(void);
__attribute__((warn_unused_result)) venue_money_money *venue_money_bench_money_to_change(void);
void venue_money_bench_refusing(bool value);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_step(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) venue_money_hour venue_money_bench_hour(uint16_t seed, uint32_t index);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_figures_raw(const money_sales_night_figures *fixed, const venue_money_hour *hours,
                                                                            uint32_t bytes, bool stored);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_figures(const venue_money_bench_given_figures *figures);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_figures_step(const venue_money_bench_given_figures *figures);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_night(int32_t night, uint8_t final, uint16_t seed);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_device_raw(const books_fiscal_device_set *event, bool stored);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_device(const venue_money_bench_given_device *device);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_device_step(const venue_money_bench_given_device *device);
__attribute__((warn_unused_result)) books_fiscal_device_set venue_money_bench_device_event(const venue_money_bench_given_device *device);
__attribute__((warn_unused_result)) evtest_rc venue_money_bench_fill_nights(uint32_t count);

#endif
