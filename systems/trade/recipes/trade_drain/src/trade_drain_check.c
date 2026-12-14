#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/trade_drain/src/trade_drain_part.h"

static bool table_present(bool present, uint32_t count, uint32_t limit) {
    if (count > limit) return false;
    return count == 0 || present;
}

static bool recipe_valid(const trade_drain_recipe *recipe) {
    if (recipe->product == 0 || recipe->count > TRADE_DRAIN_PARTS_MAX) return false;
    for (uint32_t index = 0; index < recipe->count; index++) {
        const trade_drain_part *part = &recipe->parts[index];
        if (part->stock == 0 || part->amount_milli <= 0) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (recipe->parts[earlier].stock == part->stock) return false;
        }
    }
    return true;
}

static bool recipes_valid(const trade_drain_input *input) {
    for (uint32_t index = 0; index < input->recipe_count; index++) {
        if (!recipe_valid(&input->recipes[index])) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (input->recipes[earlier].product == input->recipes[index].product) return false;
        }
    }
    return true;
}

static bool size_valid(const trade_drain_size *size) {
    bool known_unit = size->unit == TRADE_DRAIN_UNIT_ML || size->unit == TRADE_DRAIN_UNIT_PIECE;
    return size->stock != 0 && known_unit && size->size_milli > 0;
}

static bool sizes_valid(const trade_drain_input *input) {
    for (uint32_t index = 0; index < input->size_count; index++) {
        if (!size_valid(&input->sizes[index])) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (input->sizes[earlier].stock == input->sizes[index].stock) return false;
        }
    }
    return true;
}

static bool sold_valid(const trade_drain_input *input) {
    for (uint32_t index = 0; index < input->sold_count; index++) {
        if (input->sold[index].product == 0) return false;
    }
    return true;
}

bool trade_drain_input_valid(const trade_drain_input *input) {
    if (input == NULL) return false;
    if (!table_present(input->recipes != NULL, input->recipe_count, TRADE_DRAIN_RECIPES_MAX)) return false;
    if (!table_present(input->sizes != NULL, input->size_count, TRADE_DRAIN_SIZES_MAX)) return false;
    if (!table_present(input->sold != NULL, input->sold_count, TRADE_DRAIN_SOLD_MAX)) return false;
    return recipes_valid(input) && sizes_valid(input) && sold_valid(input);
}

static bool line_valid(const trade_drain_line *line) {
    bool known_unit = line->unit == TRADE_DRAIN_UNIT_ML || line->unit == TRADE_DRAIN_UNIT_PIECE;
    if (line->stock == 0) return false;
    if (line->sized) return known_unit && line->size_milli > 0;
    return line->unit == TRADE_DRAIN_UNIT_NONE && line->size_milli == 0;
}

static bool lines_valid(const trade_drain_output *output) {
    for (uint32_t index = 0; index < output->line_count; index++) {
        if (!line_valid(&output->lines[index])) return false;
        if (index > 0 && output->lines[index - 1].stock >= output->lines[index].stock) return false;
    }
    return true;
}

static bool missing_valid(const trade_drain_output *output) {
    for (uint32_t index = 0; index < output->unrecipied_count; index++) {
        if (output->unrecipied[index].product == 0) return false;
        if (index > 0 && output->unrecipied[index - 1].product >= output->unrecipied[index].product) return false;
    }
    return true;
}

bool trade_drain_output_valid(const trade_drain_output *output) {
    if (output->line_count > TRADE_DRAIN_LINES_MAX || output->unrecipied_count > TRADE_DRAIN_MISSING_MAX) return false;
    return lines_valid(output) && missing_valid(output);
}
