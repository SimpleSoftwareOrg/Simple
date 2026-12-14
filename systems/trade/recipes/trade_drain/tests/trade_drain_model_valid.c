#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/trade_drain/tests/trade_drain_model.h"

static bool parts_valid(const trade_drain_recipe *recipe) {
    if (recipe->count > 8) return false;
    for (uint32_t first = 0; first < recipe->count; first++) {
        if (recipe->parts[first].stock == 0 || recipe->parts[first].amount_milli < 1) return false;
        for (uint32_t second = first + 1; second < recipe->count; second++) {
            if (recipe->parts[first].stock == recipe->parts[second].stock) return false;
        }
    }
    return true;
}

static bool recipes_valid(const trade_drain_input *input) {
    for (uint32_t first = 0; first < input->recipe_count; first++) {
        if (input->recipes[first].product == 0 || !parts_valid(&input->recipes[first])) return false;
        for (uint32_t second = first + 1; second < input->recipe_count; second++) {
            if (input->recipes[first].product == input->recipes[second].product) return false;
        }
    }
    return true;
}

static bool sizes_valid(const trade_drain_input *input) {
    for (uint32_t first = 0; first < input->size_count; first++) {
        const trade_drain_size *size = &input->sizes[first];
        if (size->stock == 0 || size->size_milli < 1 || (size->unit != 1 && size->unit != 2)) return false;
        for (uint32_t second = first + 1; second < input->size_count; second++) {
            if (size->stock == input->sizes[second].stock) return false;
        }
    }
    return true;
}

static bool sold_valid(const trade_drain_input *input) {
    for (uint32_t row = 0; row < input->sold_count; row++) {
        if (input->sold[row].product == 0) return false;
    }
    return true;
}

bool trade_drain_model_input_valid(const trade_drain_input *input) {
    if (input->recipe_count > 512 || input->size_count > 256 || input->sold_count > 256) return false;
    return recipes_valid(input) && sizes_valid(input) && sold_valid(input);
}
