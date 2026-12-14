#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/trade_drain/src/trade_drain_part.h"

const trade_drain_recipe *trade_drain_recipe_of(const trade_drain_input *input, uint32_t product) {
    for (uint32_t index = 0; index < input->recipe_count; index++) {
        if (input->recipes[index].product == product) return &input->recipes[index];
    }
    return NULL;
}

const trade_drain_size *trade_drain_size_of(const trade_drain_input *input, uint32_t stock) {
    for (uint32_t index = 0; index < input->size_count; index++) {
        if (input->sizes[index].stock == stock) return &input->sizes[index];
    }
    return NULL;
}

static uint32_t line_position(const trade_drain_output *output, uint32_t stock) {
    uint32_t position = 0;
    while (position < output->line_count && output->lines[position].stock < stock) position++;
    return position;
}

trade_drain_line *trade_drain_line_for(trade_drain_output *output, uint32_t stock) {
    uint32_t position = line_position(output, stock);
    if (position < output->line_count && output->lines[position].stock == stock) return &output->lines[position];
    if (output->line_count >= TRADE_DRAIN_LINES_MAX) return NULL;
    size_t moved = (size_t)(output->line_count - position) * sizeof output->lines[0];
    memmove(&output->lines[position + 1], &output->lines[position], moved);
    output->lines[position] = (trade_drain_line){.stock = stock};
    output->line_count++;
    return &output->lines[position];
}

static uint32_t missing_position(const trade_drain_output *output, uint32_t product) {
    uint32_t position = 0;
    while (position < output->unrecipied_count && output->unrecipied[position].product < product) position++;
    return position;
}

trade_drain_missing *trade_drain_missing_for(trade_drain_output *output, uint32_t product) {
    uint32_t position = missing_position(output, product);
    if (position < output->unrecipied_count && output->unrecipied[position].product == product) {
        return &output->unrecipied[position];
    }
    if (output->unrecipied_count >= TRADE_DRAIN_MISSING_MAX) return NULL;
    size_t moved = (size_t)(output->unrecipied_count - position) * sizeof output->unrecipied[0];
    memmove(&output->unrecipied[position + 1], &output->unrecipied[position], moved);
    output->unrecipied[position] = (trade_drain_missing){.product = product};
    output->unrecipied_count++;
    return &output->unrecipied[position];
}
