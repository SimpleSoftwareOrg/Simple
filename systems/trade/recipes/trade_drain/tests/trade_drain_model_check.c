#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/trade_drain/tests/trade_drain_model.h"

typedef struct model_work {
    trade_drain_model_case made;
    trade_drain_model_case reversed;
    trade_drain_output actual;
    trade_drain_output expected;
    trade_drain_output first_half;
    trade_drain_output second_half;
} model_work;

static model_work work;

static void reverse_into(const trade_drain_model_case *made, trade_drain_model_case *reversed) {
    *reversed = *made;
    reversed->input.recipes = reversed->recipes;
    reversed->input.sizes = reversed->sizes;
    reversed->input.sold = reversed->sold;
    for (uint32_t index = 0; index < made->input.recipe_count; index++) {
        reversed->recipes[index] = made->recipes[made->input.recipe_count - 1u - index];
    }
    for (uint32_t index = 0; index < made->input.size_count; index++) {
        reversed->sizes[index] = made->sizes[made->input.size_count - 1u - index];
    }
    for (uint32_t index = 0; index < made->input.sold_count; index++) {
        reversed->sold[index] = made->sold[made->input.sold_count - 1u - index];
    }
}

static bool empty(const trade_drain_output *output) {
    return output->line_count == 0 && output->unrecipied_count == 0;
}

static bool order_free(void) {
    reverse_into(&work.made, &work.reversed);
    trade_drain_rc result = trade_drain_run(&work.reversed.input, &work.first_half);
    trade_drain_rc expected = trade_drain_model_expect(&work.made.input, &work.expected);
    return result == expected && trade_drain_kit_same(&work.first_half, &work.expected);
}

static trade_drain_input half_of(uint32_t first, uint32_t count) {
    trade_drain_input half = work.made.input;
    half.sold = &work.made.sold[first];
    half.sold_count = count;
    return half;
}

static bool amounts_close(const trade_drain_output *summed, const trade_drain_output *whole_run) {
    if (summed->line_count != whole_run->line_count) return false;
    for (uint32_t index = 0; index < summed->line_count; index++) {
        int64_t gap = summed->lines[index].amount_milli - whole_run->lines[index].amount_milli;
        if (summed->lines[index].stock != whole_run->lines[index].stock || gap < -1 || gap > 1) return false;
    }
    return true;
}

static bool halves_add_up(void) {
    uint32_t split = work.made.split;
    trade_drain_input first = half_of(0, split);
    trade_drain_input second = half_of(split, work.made.input.sold_count - split);
    if (trade_drain_run(&first, &work.first_half) != TRADE_DRAIN_OK) return false;
    if (trade_drain_run(&second, &work.second_half) != TRADE_DRAIN_OK) return false;
    if (trade_drain_add(&work.first_half, &work.second_half) != TRADE_DRAIN_OK) return false;
    if (work.made.whole_quantities) return trade_drain_kit_same(&work.first_half, &work.actual);
    if (work.first_half.unrecipied_count != work.actual.unrecipied_count) return false;
    return amounts_close(&work.first_half, &work.actual);
}

bool trade_drain_model_check(const uint8_t *data, size_t size) {
    trade_drain_model_decode(data, size, &work.made);
    trade_drain_rc result = trade_drain_run(&work.made.input, &work.actual);
    trade_drain_rc expected = trade_drain_model_expect(&work.made.input, &work.expected);
    if (result != expected || !trade_drain_kit_same(&work.actual, &work.expected)) return false;
    if (result != TRADE_DRAIN_OK) return empty(&work.actual) && order_free();
    if (!order_free()) return false;
    return halves_add_up();
}
