#ifndef SYSTEMS_TRADE_RECIPES_TRADE_DRAIN_TESTS_TRADE_DRAIN_KIT_H
#define SYSTEMS_TRADE_RECIPES_TRADE_DRAIN_TESTS_TRADE_DRAIN_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/recipes/trade_drain/trade_drain.h"

typedef struct trade_drain_kit {
    trade_drain_recipe recipes[TRADE_DRAIN_RECIPES_MAX + 1];
    trade_drain_size sizes[TRADE_DRAIN_SIZES_MAX + 1];
    trade_drain_sold sold[TRADE_DRAIN_SOLD_MAX + 1];
    trade_drain_input input;
    trade_drain_output output;
    trade_drain_output other;
} trade_drain_kit;

__attribute__((warn_unused_result)) trade_drain_kit *trade_drain_kit_reset(void);
__attribute__((warn_unused_result)) trade_drain_recipe *trade_drain_kit_recipe(trade_drain_kit *kit, uint32_t product);
void trade_drain_kit_part(trade_drain_recipe *recipe, uint32_t stock, int32_t amount_milli);
void trade_drain_kit_size(trade_drain_kit *kit, uint32_t stock, uint8_t unit, int32_t size_milli);
void trade_drain_kit_sold(trade_drain_kit *kit, uint32_t product, int32_t quantity_milli);
__attribute__((warn_unused_result)) trade_drain_rc trade_drain_kit_run(trade_drain_kit *kit);
__attribute__((warn_unused_result)) const trade_drain_line *trade_drain_kit_line(const trade_drain_output *output, uint32_t stock);
__attribute__((warn_unused_result)) bool trade_drain_kit_same(const trade_drain_output *first, const trade_drain_output *second);
__attribute__((warn_unused_result)) const trade_drain_missing *trade_drain_kit_missing(const trade_drain_output *output, uint32_t product);

#endif
