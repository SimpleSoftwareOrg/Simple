#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/recipes_sold/src/recipes_sold_part.h"

enum { RECORD_BYTES = sizeof(mix_sold_product) };

static void count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

uint32_t recipes_sold_slot(int32_t night) {
    int64_t days = (int64_t)night - MIX_NIGHT_MIN;
    if (days < 0) return RECIPES_SOLD_NIGHTS;
    return days % RECIPES_SOLD_NIGHTS & UINT32_MAX;
}

int32_t recipes_sold_oldest(const recipes_sold_book *book) {
    if (book == NULL || book->latest == 0) return 0;
    return book->latest - (RECIPES_SOLD_NIGHTS - 1);
}

const recipes_sold_night *recipes_sold_night_of(const recipes_sold_book *book, int32_t night) {
    uint32_t slot = recipes_sold_slot(night);
    if (book == NULL || slot >= RECIPES_SOLD_NIGHTS) return NULL;
    if (night < recipes_sold_oldest(book) || book->nights[slot].night != night) return NULL;
    return &book->nights[slot];
}

bool recipes_sold_full(const recipes_sold_night *night) {
    return night != NULL && night->count >= RECIPES_SOLD_PRODUCTS;
}

static bool lines_hold(const mix_night_sold *event, ev_bytes tail) {
    if (event->count > RECIPES_SOLD_PRODUCTS) return false;
    return tail.len == (uint32_t)event->count * RECORD_BYTES;
}

static void copy_lines(recipes_sold_night *slot, ev_bytes tail, uint16_t count) {
    memset(slot->lines, 0, sizeof slot->lines);
    for (uint16_t index = 0; index < count; index++) {
        mix_sold_product product;
        memcpy(&product, tail.bytes + (size_t)index * RECORD_BYTES, sizeof product);
        slot->lines[index].product = product.pos_id;
        slot->lines[index].quantity_milli = product.quantity_milli;
    }
}

void recipes_sold_sold_on_night_sold(recipes_sold_book *book, const ev_head *head, const mix_night_sold *event, ev_bytes tail) {
    uint32_t place = recipes_sold_slot(event->night);
    recipes_sold_night *slot;
    (void)head;
    if (place >= RECIPES_SOLD_NIGHTS || event->night > MIX_NIGHT_MAX || !lines_hold(event, tail)) {
        count_up(&book->refused);
        return;
    }
    slot = &book->nights[place];
    if (slot->night > event->night) {
        count_up(&book->stale);
        return;
    }
    slot->night = event->night;
    slot->count = event->count;
    slot->final = event->final;
    copy_lines(slot, tail, event->count);
    if (event->night > book->latest) book->latest = event->night;
    count_up(&book->kept);
}
