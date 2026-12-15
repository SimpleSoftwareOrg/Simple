#include <string.h>

#include "systems/trade/recipes/recipes_keep/src/recipes_keep_part.h"

static void count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static recipes_keep_span recipe_span(recipes_book *book) {
    return (recipes_keep_span){.base = book->recipes, .count = &book->recipe_count, .cap = RECIPES_KEEP_RECIPES,
                               .stride = sizeof book->recipes[0]};
}

static recipes_keep_span size_span(recipes_book *book) {
    return (recipes_keep_span){.base = book->sizes, .count = &book->size_count, .cap = RECIPES_KEEP_SIZES,
                               .stride = sizeof book->sizes[0]};
}

static bool parts_hold(const trade_drain_part *parts, uint8_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (parts[index].stock == 0 || parts[index].amount_milli <= 0) return false;
        if (parts[index].amount_milli > RECIPES_AMOUNT_MILLI_MAX) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (parts[earlier].stock == parts[index].stock) return false;
        }
    }
    return true;
}

static bool recipe_parts(const recipes_recipe_set *event, ev_bytes tail, trade_drain_part *parts) {
    if (event->product == 0 || event->count > RECIPES_PARTS_MAX || tail.len != event->count * sizeof(recipes_part)) return false;
    if (tail.len > 0u) memcpy(parts, tail.bytes, tail.len);
    return parts_hold(parts, event->count);
}

void recipes_keep_book_on_recipe_set(recipes_book *book, const ev_head *head, const recipes_recipe_set *event, ev_bytes tail) {
    trade_drain_part parts[RECIPES_PARTS_MAX];
    recipes_keep_span span = recipe_span(book);
    uint32_t place;
    (void)head;
    memset(parts, 0, sizeof parts);
    if (!recipe_parts(event, tail, parts)) {
        count_up(&book->refused);
        return;
    }
    place = recipes_keep_open(&span, event->product);
    if (place == RECIPES_KEEP_NONE) {
        count_up(&book->recipes_full);
        return;
    }
    book->recipes[place].count = event->count;
    memcpy(book->recipes[place].parts, parts, sizeof parts);
}

void recipes_keep_book_on_recipe_dropped(recipes_book *book, const ev_head *head, const recipes_recipe_dropped *event) {
    (void)head;
    recipes_keep_span span = recipe_span(book);
    if (event->product == 0) return;
    recipes_keep_close(&span, event->product);
}

void recipes_keep_book_on_size_set(recipes_book *book, const ev_head *head, const recipes_size_set *event) {
    (void)head;
    recipes_keep_span span = size_span(book);
    bool unit_known = event->unit == RECIPES_UNIT_ML || event->unit == RECIPES_UNIT_PIECE;
    uint32_t place;
    if (event->stock == 0 || !unit_known || event->size_milli <= 0 || event->size_milli > RECIPES_SIZE_MILLI_MAX) {
        count_up(&book->refused);
        return;
    }
    place = recipes_keep_open(&span, event->stock);
    if (place == RECIPES_KEEP_NONE) {
        count_up(&book->sizes_full);
        return;
    }
    book->sizes[place].unit = event->unit;
    book->sizes[place].size_milli = event->size_milli;
}
