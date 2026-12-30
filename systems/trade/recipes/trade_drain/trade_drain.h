#ifndef SYSTEMS_TRADE_SHARED_TRADE_DRAIN_TRADE_DRAIN_H
#define SYSTEMS_TRADE_SHARED_TRADE_DRAIN_TRADE_DRAIN_H

#include <stdbool.h>
#include <stdint.h>

enum {
    TRADE_DRAIN_PARTS_MAX = 8,
    TRADE_DRAIN_RECIPES_MAX = 512,
    TRADE_DRAIN_SIZES_MAX = 256,
    TRADE_DRAIN_SOLD_MAX = 256,
    TRADE_DRAIN_LINES_MAX = 256,
    TRADE_DRAIN_MISSING_MAX = 256,
    TRADE_DRAIN_MILLI = 1000
};

typedef enum trade_drain_unit {
    TRADE_DRAIN_UNIT_NONE = 0,
    TRADE_DRAIN_UNIT_ML = 1,
    TRADE_DRAIN_UNIT_PIECE = 2
} trade_drain_unit;

typedef enum trade_drain_rc {
    TRADE_DRAIN_OK = 0,
    TRADE_DRAIN_ARG = 1,
    TRADE_DRAIN_OVERFLOW = 2,
    TRADE_DRAIN_FULL = 3
} trade_drain_rc;

typedef struct trade_drain_part {
    uint32_t stock;
    int32_t amount_milli;
} trade_drain_part;

typedef struct trade_drain_recipe {
    uint32_t product;
    uint8_t count;
    trade_drain_part parts[TRADE_DRAIN_PARTS_MAX];
} trade_drain_recipe;

typedef struct trade_drain_size {
    uint32_t stock;
    uint8_t unit;
    int32_t size_milli;
} trade_drain_size;

typedef struct trade_drain_sold {
    uint32_t product;
    int32_t quantity_milli;
} trade_drain_sold;

typedef struct trade_drain_line {
    uint32_t stock;
    int64_t amount_milli;
    int64_t whole;
    int64_t rest_milli;
    uint8_t unit;
    bool sized;
    int32_t size_milli;
} trade_drain_line;

typedef struct trade_drain_missing {
    uint32_t product;
    int64_t quantity_milli;
} trade_drain_missing;

typedef struct trade_drain_input {
    const trade_drain_recipe *recipes;
    uint32_t recipe_count;
    const trade_drain_size *sizes;
    uint32_t size_count;
    const trade_drain_sold *sold;
    uint32_t sold_count;
} trade_drain_input;

typedef struct trade_drain_output {
    uint32_t line_count;
    uint32_t unrecipied_count;
    trade_drain_line lines[TRADE_DRAIN_LINES_MAX];
    trade_drain_missing unrecipied[TRADE_DRAIN_MISSING_MAX];
} trade_drain_output;

void trade_drain_clear(trade_drain_output *output);
__attribute__((warn_unused_result)) trade_drain_rc trade_drain_run(const trade_drain_input *input, trade_drain_output *output);
__attribute__((warn_unused_result)) trade_drain_rc trade_drain_add(trade_drain_output *output, const trade_drain_output *other);

#endif
