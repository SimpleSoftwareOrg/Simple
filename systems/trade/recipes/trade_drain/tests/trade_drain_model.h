#ifndef SYSTEMS_TRADE_RECIPES_TRADE_DRAIN_TESTS_TRADE_DRAIN_MODEL_H
#define SYSTEMS_TRADE_RECIPES_TRADE_DRAIN_TESTS_TRADE_DRAIN_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/trade_drain/tests/trade_drain_kit.h"

typedef struct trade_drain_model_case {
    trade_drain_recipe recipes[TRADE_DRAIN_RECIPES_MAX];
    trade_drain_size sizes[TRADE_DRAIN_SIZES_MAX];
    trade_drain_sold sold[TRADE_DRAIN_SOLD_MAX];
    trade_drain_input input;
    bool whole_quantities;
    uint32_t split;
} trade_drain_model_case;

typedef struct trade_drain_model_bytes {
    const uint8_t *data;
    size_t size;
    size_t used;
} trade_drain_model_bytes;

__attribute__((warn_unused_result)) uint8_t trade_drain_model_byte(trade_drain_model_bytes *bytes);
void trade_drain_model_decode(const uint8_t *data, size_t size, trade_drain_model_case *made);
__attribute__((warn_unused_result)) trade_drain_rc trade_drain_model_expect(const trade_drain_input *input, trade_drain_output *expected);
__attribute__((warn_unused_result)) bool trade_drain_model_input_valid(const trade_drain_input *input);
__attribute__((warn_unused_result)) bool trade_drain_model_check(const uint8_t *data, size_t size);

#endif
