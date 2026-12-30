#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_DRAINED_TESTS_RECIPES_DRAINED_BENCH_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_DRAINED_TESTS_RECIPES_DRAINED_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/recipes/recipes_drained/recipes_drained.h"

enum { DRAINED_BENCH_NIGHT = 20820, DRAINED_BENCH_EMITS = 8, DRAINED_BENCH_GIN = 201, DRAINED_BENCH_TONIC = 202 };

enum { DRAINED_BENCH_BEER = 601, DRAINED_BENCH_WINE = 1000000001 };

enum { DRAINED_BENCH_GIN_TONIC = 301, DRAINED_BENCH_TICKET = 401, DRAINED_BENCH_GROUP_ENTRY = 9 };

typedef struct drained_bench_emit {
    uint16_t kind;
    uint8_t reserved[2];
    uint32_t bytes;
    unsigned char payload[RECIPES_NIGHT_DRAINED_BYTES + RECIPES_DRAINED_MAX * sizeof(recipes_drained_stock)];
} drained_bench_emit;

typedef struct drained_bench_run {
    drained_bench_emit emits[DRAINED_BENCH_EMITS];
    uint32_t count;
    uint32_t commits;
} drained_bench_run;

void drained_bench_reset(void);
__attribute__((warn_unused_result)) recipes_book *drained_bench_recipes(void);
__attribute__((warn_unused_result)) recipes_sold_book *drained_bench_sold(void);
__attribute__((warn_unused_result)) recipes_drained_book *drained_bench_book(void);

void drained_bench_menu(void);
void drained_bench_recipe(uint32_t product, uint32_t stock, int32_t amount_milli);
void drained_bench_sold_line(int32_t night, uint32_t product, int32_t quantity_milli, int64_t cents);
void drained_bench_night_sold(int32_t night, int64_t time_s);
void drained_bench_article(uint32_t product, int32_t pack_milli, int64_t time_s);
void drained_bench_change(uint16_t kind, uint32_t key, int64_t time_s);

__attribute__((warn_unused_result)) const drained_bench_run *drained_bench_handle(uint16_t handler, int64_t time_s);
__attribute__((warn_unused_result)) const drained_bench_run *drained_bench_tick(int64_t time_s);
__attribute__((warn_unused_result)) uint32_t drained_bench_sent(const drained_bench_run *run);
__attribute__((warn_unused_result)) bool drained_bench_night(const drained_bench_run *run, uint32_t index, recipes_night_drained *head,
                                                             recipes_drained_stock *first);
__attribute__((warn_unused_result)) bool drained_bench_wake(const drained_bench_run *run, clock_wake *wake);

#endif
