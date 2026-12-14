#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/trade_drain/tests/trade_drain_kit.h"

static trade_drain_kit shared_kit;

trade_drain_kit *trade_drain_kit_reset(void) {
    memset(&shared_kit, 0, sizeof shared_kit);
    shared_kit.input.recipes = shared_kit.recipes;
    shared_kit.input.sizes = shared_kit.sizes;
    shared_kit.input.sold = shared_kit.sold;
    return &shared_kit;
}

trade_drain_recipe *trade_drain_kit_recipe(trade_drain_kit *kit, uint32_t product) {
    uint32_t place = kit->input.recipe_count;
    if (place > TRADE_DRAIN_RECIPES_MAX) place = TRADE_DRAIN_RECIPES_MAX;
    else kit->input.recipe_count++;
    kit->recipes[place] = (trade_drain_recipe){.product = product};
    return &kit->recipes[place];
}

void trade_drain_kit_part(trade_drain_recipe *recipe, uint32_t stock, int32_t amount_milli) {
    if (recipe->count >= TRADE_DRAIN_PARTS_MAX) return;
    recipe->parts[recipe->count] = (trade_drain_part){.stock = stock, .amount_milli = amount_milli};
    recipe->count++;
}

void trade_drain_kit_size(trade_drain_kit *kit, uint32_t stock, uint8_t unit, int32_t size_milli) {
    uint32_t place = kit->input.size_count;
    if (place > TRADE_DRAIN_SIZES_MAX) return;
    kit->sizes[place] = (trade_drain_size){.stock = stock, .unit = unit, .size_milli = size_milli};
    kit->input.size_count++;
}

void trade_drain_kit_sold(trade_drain_kit *kit, uint32_t product, int32_t quantity_milli) {
    uint32_t place = kit->input.sold_count;
    if (place > TRADE_DRAIN_SOLD_MAX) return;
    kit->sold[place] = (trade_drain_sold){.product = product, .quantity_milli = quantity_milli};
    kit->input.sold_count++;
}

trade_drain_rc trade_drain_kit_run(trade_drain_kit *kit) {
    return trade_drain_run(&kit->input, &kit->output);
}

const trade_drain_line *trade_drain_kit_line(const trade_drain_output *output, uint32_t stock) {
    for (uint32_t index = 0; index < output->line_count && index < TRADE_DRAIN_LINES_MAX; index++) {
        if (output->lines[index].stock == stock) return &output->lines[index];
    }
    return NULL;
}

const trade_drain_missing *trade_drain_kit_missing(const trade_drain_output *output, uint32_t product) {
    for (uint32_t index = 0; index < output->unrecipied_count && index < TRADE_DRAIN_MISSING_MAX; index++) {
        if (output->unrecipied[index].product == product) return &output->unrecipied[index];
    }
    return NULL;
}

static bool same_line(const trade_drain_line *first, const trade_drain_line *second) {
    if (first->stock != second->stock || first->amount_milli != second->amount_milli) return false;
    if (first->whole != second->whole || first->rest_milli != second->rest_milli) return false;
    return first->unit == second->unit && first->sized == second->sized && first->size_milli == second->size_milli;
}

static bool same_missing(const trade_drain_missing *first, const trade_drain_missing *second) {
    return first->product == second->product && first->quantity_milli == second->quantity_milli;
}

bool trade_drain_kit_same(const trade_drain_output *first, const trade_drain_output *second) {
    if (first->line_count != second->line_count || first->unrecipied_count != second->unrecipied_count) return false;
    if (first->line_count > TRADE_DRAIN_LINES_MAX || first->unrecipied_count > TRADE_DRAIN_MISSING_MAX) return false;
    for (uint32_t index = 0; index < first->line_count; index++) {
        if (!same_line(&first->lines[index], &second->lines[index])) return false;
    }
    for (uint32_t index = 0; index < first->unrecipied_count; index++) {
        if (!same_missing(&first->unrecipied[index], &second->unrecipied[index])) return false;
    }
    return true;
}
