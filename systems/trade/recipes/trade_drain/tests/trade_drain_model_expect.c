#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/trade_drain/tests/trade_drain_model.h"

enum { STOCKS_SEEN_MAX = TRADE_DRAIN_SOLD_MAX * TRADE_DRAIN_PARTS_MAX };

typedef struct model_sums {
    uint32_t stocks[STOCKS_SEEN_MAX];
    uint32_t stock_count;
    uint64_t gained[STOCKS_SEEN_MAX];
    uint64_t returned[STOCKS_SEEN_MAX];
    bool overflowed;
} model_sums;

static model_sums sums;

static const trade_drain_recipe *recipe_for(const trade_drain_input *input, uint32_t product) {
    const trade_drain_recipe *found = NULL;
    for (uint32_t index = input->recipe_count; index > 0; index--) {
        if (input->recipes[index - 1].product == product) found = &input->recipes[index - 1];
    }
    return found;
}

static bool seen(uint32_t stock) {
    for (uint32_t index = 0; index < sums.stock_count; index++) {
        if (sums.stocks[index] == stock) return true;
    }
    return false;
}

static void sort_stocks(void) {
    for (uint32_t index = 0; index < sums.stock_count; index++) {
        uint32_t smallest = index;
        for (uint32_t later = index + 1; later < sums.stock_count; later++) {
            if (sums.stocks[later] < sums.stocks[smallest]) smallest = later;
        }
        uint32_t kept = sums.stocks[index];
        sums.stocks[index] = sums.stocks[smallest];
        sums.stocks[smallest] = kept;
    }
}

static void collect_stocks(const trade_drain_input *input) {
    sums.stock_count = 0;
    for (uint32_t row = 0; row < input->sold_count; row++) {
        const trade_drain_recipe *recipe = recipe_for(input, input->sold[row].product);
        for (uint32_t part = 0; recipe != NULL && part < recipe->count; part++) {
            if (seen(recipe->parts[part].stock)) continue;
            sums.stocks[sums.stock_count] = recipe->parts[part].stock;
            sums.stock_count++;
        }
    }
    sort_stocks();
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)(-(value + 1)) + 1u : (uint64_t)value;
}

static void add_term(uint64_t *total, uint64_t term) {
    if (sums.overflowed) return;
    *total += term;
    if (*total > (uint64_t)INT64_MAX) sums.overflowed = true;
}

static uint32_t stock_index(uint32_t stock) {
    uint32_t index = 0;
    while (index < sums.stock_count && sums.stocks[index] != stock) index++;
    return index;
}

static void sum_row(const trade_drain_recipe *recipe, int32_t quantity) {
    for (uint32_t part = 0; part < recipe->count; part++) {
        uint32_t index = stock_index(recipe->parts[part].stock);
        uint64_t term = magnitude(quantity) * (uint64_t)recipe->parts[part].amount_milli;
        if (quantity >= 0) add_term(&sums.gained[index], term);
        else add_term(&sums.returned[index], term);
    }
}

static bool sum_stocks(const trade_drain_input *input) {
    sums.overflowed = false;
    for (uint32_t index = 0; index < sums.stock_count; index++) {
        sums.gained[index] = 0;
        sums.returned[index] = 0;
    }
    for (uint32_t row = 0; row < input->sold_count; row++) {
        const trade_drain_recipe *recipe = recipe_for(input, input->sold[row].product);
        if (recipe != NULL) sum_row(recipe, input->sold[row].quantity_milli);
    }
    return !sums.overflowed;
}

static int64_t rounded_milli(uint32_t index) {
    bool negative = sums.returned[index] > sums.gained[index];
    uint64_t net = negative ? sums.returned[index] - sums.gained[index] : sums.gained[index] - sums.returned[index];
    int64_t milli = (int64_t)((net + 500u) / 1000u);
    return negative ? -milli : milli;
}

static const trade_drain_size *size_for(const trade_drain_input *input, uint32_t stock) {
    for (uint32_t index = 0; index < input->size_count; index++) {
        if (input->sizes[index].stock == stock) return &input->sizes[index];
    }
    return NULL;
}

static void split_bottles(trade_drain_line *line, const trade_drain_size *size) {
    line->sized = size != NULL;
    if (size == NULL) return;
    line->unit = size->unit;
    line->size_milli = size->size_milli;
    if (line->amount_milli >= 0) {
        line->whole = line->amount_milli / size->size_milli;
    } else {
        uint64_t short_by = magnitude(line->amount_milli);
        line->whole = -(int64_t)((short_by + (uint64_t)size->size_milli - 1u) / (uint64_t)size->size_milli);
    }
    line->rest_milli = line->amount_milli - line->whole * size->size_milli;
}

static void collect_missing(const trade_drain_input *input, trade_drain_output *expected) {
    for (uint32_t row = 0; row < input->sold_count; row++) {
        uint32_t product = input->sold[row].product;
        if (recipe_for(input, product) != NULL) continue;
        uint32_t place = 0;
        while (place < expected->unrecipied_count && expected->unrecipied[place].product < product) place++;
        if (place == expected->unrecipied_count || expected->unrecipied[place].product != product) {
            for (uint32_t moved = expected->unrecipied_count; moved > place; moved--) expected->unrecipied[moved] = expected->unrecipied[moved - 1];
            expected->unrecipied[place] = (trade_drain_missing){.product = product};
            expected->unrecipied_count++;
        }
        expected->unrecipied[place].quantity_milli += input->sold[row].quantity_milli;
    }
}

trade_drain_rc trade_drain_model_expect(const trade_drain_input *input, trade_drain_output *expected) {
    memset(expected, 0, sizeof *expected);
    if (!trade_drain_model_input_valid(input)) return TRADE_DRAIN_ARG;
    collect_stocks(input);
    if (sums.stock_count > TRADE_DRAIN_LINES_MAX) return TRADE_DRAIN_FULL;
    if (!sum_stocks(input)) return TRADE_DRAIN_OVERFLOW;
    collect_missing(input, expected);
    for (uint32_t index = 0; index < sums.stock_count; index++) {
        trade_drain_line *line = &expected->lines[index];
        *line = (trade_drain_line){.stock = sums.stocks[index], .amount_milli = rounded_milli(index)};
        split_bottles(line, size_for(input, line->stock));
    }
    expected->line_count = sums.stock_count;
    return TRADE_DRAIN_OK;
}
