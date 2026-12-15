#include <string.h>

#include "systems/trade/recipes/recipes_drained/src/recipes_drained_part.h"

static const char recipes_drained_entry_category[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";

static uint32_t bounded(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static bool named_entry(const recipes_category *category) {
    size_t bytes = sizeof recipes_drained_entry_category - 1u;
    if (category == NULL) return false;
    return memcmp(category->name, recipes_drained_entry_category, bytes) == 0 && category->name[bytes] == 0;
}

static bool is_entry(const recipes_book *recipes, uint32_t product) {
    const recipes_item *item = recipes_book_item(recipes, product);
    if (item == NULL) return false;
    for (uint32_t index = 0; index < item->group_count && index < RECIPES_KEEP_GROUPS; index++) {
        if (named_entry(recipes_book_category(recipes, item->groups[index]))) return true;
    }
    return false;
}

static int64_t entries_of(const recipes_book *recipes, const recipes_sold_night *sold) {
    int64_t entries = 0;
    for (uint32_t index = 0; index < sold->count && index < RECIPES_SOLD_PRODUCTS; index++) {
        if (is_entry(recipes, sold->lines[index].product)) entries += sold->lines[index].quantity_milli;
    }
    return entries;
}

static uint16_t drain(const recipes_book *recipes, const recipes_sold_night *sold, trade_drain_output *output, uint8_t *flags) {
    trade_drain_input input = {.recipes = recipes->recipes, .recipe_count = bounded(recipes->recipe_count, RECIPES_KEEP_RECIPES),
                               .sizes = recipes->sizes, .size_count = bounded(recipes->size_count, RECIPES_KEEP_SIZES),
                               .sold = sold->lines, .sold_count = bounded(sold->count, RECIPES_SOLD_PRODUCTS)};
    trade_drain_clear(output);
    if (trade_drain_run(&input, output) != TRADE_DRAIN_OK) {
        *flags = RECIPES_DRAINED_PARTIAL;
        return 0;
    }
    return bounded(output->line_count, RECIPES_DRAINED_MAX) & UINT16_MAX;
}

static void write_lines(unsigned char *into, const trade_drain_output *output, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        const trade_drain_line *line = &output->lines[index];
        recipes_drained_stock stock = {.stock = line->stock, .unit = line->unit, .amount_milli = line->amount_milli};
        memcpy(into + (size_t)index * sizeof stock, &stock, sizeof stock);
    }
}

bool recipes_drained_send(ev_out *out, const recipes_drained_books *books, recipes_night_drained *head, recipes_drained_scratch *scratch) {
    const recipes_sold_night *sold = recipes_sold_night_of(books->sold, head->night);
    const recipes_drained_night *slot = recipes_drained_night_of(&scratch->after, head->night);
    unsigned char *tail;
    if (sold == NULL || slot == NULL) return false;
    head->count = drain(books->recipes, sold, &scratch->drained, &head->flags);
    head->gross_cents = slot->gross_cents;
    head->entries_milli = entries_of(books->recipes, sold);
    tail = recipes_drained_emit_night_drained(out, head, (uint32_t)head->count * sizeof(recipes_drained_stock));
    if (tail == NULL) return false;
    write_lines(tail, &scratch->drained, head->count);
    ev_commit(out);
    return true;
}
