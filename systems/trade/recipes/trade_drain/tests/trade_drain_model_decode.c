#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/trade_drain/tests/trade_drain_model.h"

enum { FLAG_WIDE = 1, FLAG_WHOLE = 2, FLAG_LOOSE = 4, RECIPES_DRAWN = 40, WIDE_RECIPES_DRAWN = 96, SIZES_DRAWN = 12, SOLD_DRAWN = 64 };

typedef struct draw {
    trade_drain_model_bytes bytes;
    uint8_t flags;
} draw;

uint8_t trade_drain_model_byte(trade_drain_model_bytes *bytes) {
    if (bytes->used >= bytes->size) return 0;
    uint8_t value = bytes->data[bytes->used];
    bytes->used++;
    return value;
}

static uint8_t next(draw *from) {
    return trade_drain_model_byte(&from->bytes);
}

static bool rare(draw *from) {
    return (from->flags & FLAG_LOOSE) != 0 && next(from) == 7u;
}

static int32_t pick_amount(draw *from) {
    static const int32_t amounts[] = {1, 499, 500, 999, 1000, 40000, 700000, INT32_MAX, INT32_MAX - 1, 123457};
    static const int32_t wrong[] = {0, -1, INT32_MIN};
    if (rare(from)) return wrong[next(from) % 3u];
    return amounts[next(from) % 10u];
}

static int32_t pick_quantity(draw *from) {
    static const int32_t loose[] = {1000, -1000, 1, -1, 500, -500, 3000, 0, INT32_MAX, INT32_MIN, -INT32_MAX, 999};
    static const int32_t whole[] = {1000, -1000, 3000, 0, 2000000, -2000000, 2147483000, -2147483000};
    if ((from->flags & FLAG_WHOLE) != 0) return whole[next(from) % 8u];
    return loose[next(from) % 12u];
}

static int32_t pick_size(draw *from) {
    static const int32_t sizes[] = {1, 1000, 24000, 700000, 1000000, INT32_MAX, 333};
    if (rare(from)) return next(from) % 2u == 0 ? 0 : -5;
    return sizes[next(from) % 7u];
}

static uint32_t pick_stock(draw *from) {
    if ((from->flags & FLAG_WIDE) == 0) return 1u + next(from) % 16u;
    uint32_t high = next(from);
    return 1u + (high * 256u + next(from)) % 1000u;
}

static bool stock_taken(const trade_drain_recipe *recipe, uint32_t stock) {
    for (uint32_t index = 0; index < recipe->count; index++) {
        if (recipe->parts[index].stock == stock) return true;
    }
    return false;
}

static uint32_t pick_product(draw *from, uint32_t index) {
    if (rare(from)) return 0;
    if (index > 0 && rare(from)) return index;
    return index + 1u;
}

static void decode_recipe(draw *from, trade_drain_recipe *recipe, uint32_t index) {
    uint8_t wanted = 9;
    if (!rare(from)) wanted = next(from) % 9u;
    recipe->product = pick_product(from, index);
    for (uint8_t part = 0; part < wanted && part < TRADE_DRAIN_PARTS_MAX; part++) {
        uint32_t stock = rare(from) ? 0u : pick_stock(from);
        int32_t amount = pick_amount(from);
        if (stock_taken(recipe, stock) && !rare(from)) continue;
        recipe->parts[recipe->count] = (trade_drain_part){.stock = stock, .amount_milli = amount};
        recipe->count++;
    }
    if (wanted > TRADE_DRAIN_PARTS_MAX) recipe->count = wanted;
}

static bool size_taken(const trade_drain_model_case *made, uint32_t stock) {
    for (uint32_t index = 0; index < made->input.size_count; index++) {
        if (made->sizes[index].stock == stock) return true;
    }
    return false;
}

static uint8_t pick_unit(draw *from) {
    if (rare(from)) return next(from) % 2u == 0 ? 0u : 3u;
    uint8_t unit = next(from) % 2u;
    unit++;
    return unit;
}

static void decode_sizes(draw *from, trade_drain_model_case *made) {
    uint32_t wanted = next(from) % SIZES_DRAWN;
    for (uint32_t index = 0; index < wanted; index++) {
        uint32_t stock = rare(from) ? 0u : pick_stock(from);
        uint8_t unit = pick_unit(from);
        int32_t size = pick_size(from);
        if (size_taken(made, stock) && !rare(from)) continue;
        made->sizes[made->input.size_count] = (trade_drain_size){.stock = stock, .unit = unit, .size_milli = size};
        made->input.size_count++;
    }
}

static void decode_sold(draw *from, trade_drain_model_case *made) {
    uint32_t wanted = next(from) % SOLD_DRAWN;
    if (next(from) >= 224) wanted = TRADE_DRAIN_SOLD_MAX;
    for (uint32_t index = 0; index < wanted; index++) {
        uint32_t product = 1u + next(from) % (made->input.recipe_count + 4u);
        if (rare(from)) product = 0;
        made->sold[index] = (trade_drain_sold){.product = product, .quantity_milli = pick_quantity(from)};
    }
    made->input.sold_count = wanted;
}

void trade_drain_model_decode(const uint8_t *data, size_t size, trade_drain_model_case *made) {
    draw from = {.bytes = {.data = data, .size = size}};
    memset(made, 0, sizeof *made);
    from.flags = next(&from);
    made->input.recipes = made->recipes;
    made->input.sizes = made->sizes;
    made->input.sold = made->sold;
    made->input.recipe_count = next(&from) % ((from.flags & FLAG_WIDE) != 0 ? WIDE_RECIPES_DRAWN : RECIPES_DRAWN);
    for (uint32_t index = 0; index < made->input.recipe_count; index++) decode_recipe(&from, &made->recipes[index], index);
    decode_sizes(&from, made);
    decode_sold(&from, made);
    made->whole_quantities = (from.flags & FLAG_WHOLE) != 0;
    made->split = next(&from) % (made->input.sold_count + 1u);
}
