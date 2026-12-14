#ifndef SYSTEMS_TRADE_RECIPES_TRADE_DRAIN_SRC_TRADE_DRAIN_PART_H
#define SYSTEMS_TRADE_RECIPES_TRADE_DRAIN_SRC_TRADE_DRAIN_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/recipes/trade_drain/trade_drain.h"

bool trade_drain_input_valid(const trade_drain_input *input);
bool trade_drain_output_valid(const trade_drain_output *output);
const trade_drain_recipe *trade_drain_recipe_of(const trade_drain_input *input, uint32_t product);
const trade_drain_size *trade_drain_size_of(const trade_drain_input *input, uint32_t stock);
trade_drain_line *trade_drain_line_for(trade_drain_output *output, uint32_t stock);
trade_drain_missing *trade_drain_missing_for(trade_drain_output *output, uint32_t product);
void trade_drain_shape(trade_drain_line *line);
bool trade_drain_sum_fits(int64_t left, int64_t right);

#endif
