#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/trade_drain/src/trade_drain_part.h"

enum { HALF_DIVISOR = 2 };

void trade_drain_clear(trade_drain_output *output) {
    if (output == NULL) return;
    memset(output, 0, sizeof *output);
}

static trade_drain_rc place_sold(trade_drain_output *output, const trade_drain_input *input, const trade_drain_sold *sold) {
    const trade_drain_recipe *recipe = trade_drain_recipe_of(input, sold->product);
    if (recipe == NULL) {
        trade_drain_missing *missing = trade_drain_missing_for(output, sold->product);
        if (missing == NULL) return TRADE_DRAIN_FULL;
        missing->quantity_milli += sold->quantity_milli;
        return TRADE_DRAIN_OK;
    }
    for (uint32_t index = 0; index < recipe->count; index++) {
        if (trade_drain_line_for(output, recipe->parts[index].stock) == NULL) return TRADE_DRAIN_FULL;
    }
    return TRADE_DRAIN_OK;
}

static trade_drain_rc gather_part(trade_drain_output *output, const trade_drain_part *part, int32_t quantity_milli) {
    trade_drain_line *line = trade_drain_line_for(output, part->stock);
    int64_t millionths = (int64_t)quantity_milli * part->amount_milli;
    if (line == NULL) return TRADE_DRAIN_FULL;
    if (millionths >= 0 && line->whole > INT64_MAX - millionths) return TRADE_DRAIN_OVERFLOW;
    if (millionths < 0 && line->rest_milli < -INT64_MAX - millionths) return TRADE_DRAIN_OVERFLOW;
    if (millionths >= 0) line->whole += millionths;
    else line->rest_milli += millionths;
    return TRADE_DRAIN_OK;
}

static trade_drain_rc gather_sold(trade_drain_output *output, const trade_drain_input *input, const trade_drain_sold *sold) {
    const trade_drain_recipe *recipe = trade_drain_recipe_of(input, sold->product);
    if (recipe == NULL) return TRADE_DRAIN_OK;
    for (uint32_t index = 0; index < recipe->count; index++) {
        trade_drain_rc result = gather_part(output, &recipe->parts[index], sold->quantity_milli);
        if (result != TRADE_DRAIN_OK) return result;
    }
    return TRADE_DRAIN_OK;
}

static int64_t milli_of(int64_t millionths) {
    int64_t milli = millionths / TRADE_DRAIN_MILLI;
    int64_t left = millionths % TRADE_DRAIN_MILLI;
    if (left >= TRADE_DRAIN_MILLI / HALF_DIVISOR) milli++;
    if (left <= -(TRADE_DRAIN_MILLI / HALF_DIVISOR)) milli--;
    return milli;
}

static void apply_size(trade_drain_line *line, const trade_drain_size *size) {
    line->sized = false;
    line->unit = TRADE_DRAIN_UNIT_NONE;
    line->size_milli = 0;
    if (size == NULL) return;
    line->sized = true;
    line->unit = size->unit;
    line->size_milli = size->size_milli;
}

static void settle(trade_drain_output *output, const trade_drain_input *input) {
    for (uint32_t index = 0; index < output->line_count; index++) {
        trade_drain_line *line = &output->lines[index];
        line->amount_milli = milli_of(line->whole + line->rest_milli);
        apply_size(line, trade_drain_size_of(input, line->stock));
        trade_drain_shape(line);
    }
}

static trade_drain_rc each_sold(trade_drain_output *output, const trade_drain_input *input, bool gathering) {
    for (uint32_t index = 0; index < input->sold_count; index++) {
        const trade_drain_sold *sold = &input->sold[index];
        trade_drain_rc result = gathering ? gather_sold(output, input, sold) : place_sold(output, input, sold);
        if (result != TRADE_DRAIN_OK) return result;
    }
    return TRADE_DRAIN_OK;
}

trade_drain_rc trade_drain_run(const trade_drain_input *input, trade_drain_output *output) {
    if (output == NULL) return TRADE_DRAIN_ARG;
    trade_drain_clear(output);
    if (!trade_drain_input_valid(input)) return TRADE_DRAIN_ARG;
    trade_drain_rc result = each_sold(output, input, false);
    if (result == TRADE_DRAIN_OK) result = each_sold(output, input, true);
    if (result != TRADE_DRAIN_OK) {
        trade_drain_clear(output);
        return result;
    }
    settle(output, input);
    return TRADE_DRAIN_OK;
}
