#include <string.h>

#include "systems/trade/recipes/recipes_drained/src/recipes_drained_part.h"

enum { MICROS_PER_SECOND = 1000000, PRODUCT_BYTES = sizeof(mix_sold_product) };

static void count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

uint32_t recipes_drained_slot(int32_t night) {
    return recipes_sold_slot(night);
}

const recipes_drained_night *recipes_drained_night_of(const recipes_drained_book *book, int32_t night) {
    uint32_t slot = recipes_drained_slot(night);
    if (book == NULL || slot >= RECIPES_DRAINED_NIGHTS || book->nights[slot].night != night) return NULL;
    return &book->nights[slot];
}

static int64_t gross_of(ev_bytes tail, uint16_t count) {
    int64_t gross = 0;
    for (uint16_t index = 0; index < count; index++) {
        mix_sold_product product;
        memcpy(&product, tail.bytes + (size_t)index * PRODUCT_BYTES, sizeof product);
        if (product.cents > 0 && gross > INT64_MAX - product.cents) gross = INT64_MAX;
        else if (product.cents < 0 && gross < INT64_MIN - product.cents) gross = INT64_MIN;
        else gross += product.cents;
    }
    return gross;
}

void recipes_drained_book_on_night_sold(recipes_drained_book *book, const ev_head *head, const mix_night_sold *event, ev_bytes tail) {
    uint32_t place = recipes_drained_slot(event->night);
    recipes_drained_night *slot;
    (void)head;
    if (place >= RECIPES_DRAINED_NIGHTS || event->count > MIX_SOLD_MAX || tail.len != (uint32_t)event->count * PRODUCT_BYTES) {
        count_up(&book->refused);
        return;
    }
    slot = &book->nights[place];
    if (slot->night > event->night) return;
    if (slot->night != event->night) {
        memset(slot, 0, sizeof *slot);
        slot->night = event->night;
    }
    slot->pending = 1;
    slot->gross_cents = gross_of(tail, event->count);
}

static void note_change(recipes_drained_book *book, const ev_head *head, uint32_t key, uint8_t what) {
    if (book->gen == UINT32_MAX) return;
    book->gen++;
    book->changes[book->gen % RECIPES_DRAINED_CHANGES] = (recipes_drained_change){.key = key, .gen = book->gen, .what = what};
    book->changed_s = ev_time_known(head) ? head->time_us / MICROS_PER_SECOND : 0;
}

void recipes_drained_book_on_recipe(recipes_drained_book *book, const ev_head *head, const recipes_recipe_set *event) {
    note_change(book, head, event->product, RECIPES_CHANGED_PRODUCT);
}

void recipes_drained_book_on_dropped(recipes_drained_book *book, const ev_head *head, const recipes_recipe_dropped *event) {
    note_change(book, head, event->product, RECIPES_CHANGED_PRODUCT);
}

void recipes_drained_book_on_size_set(recipes_drained_book *book, const ev_head *head, const recipes_size_set *event) {
    note_change(book, head, event->stock, RECIPES_CHANGED_STOCK);
}

void recipes_drained_book_on_article(recipes_drained_book *book, const ev_head *head, const supply_article_set *event) {
    if (event->stock != 0 && event->unit == SUPPLY_UNIT_PIECE) note_change(book, head, event->stock, RECIPES_CHANGED_PRODUCT);
}

void recipes_drained_book_on_night_drained(recipes_drained_book *book, const ev_head *head, const recipes_night_drained *event) {
    uint32_t place = recipes_drained_slot(event->night);
    recipes_drained_night *slot;
    (void)head;
    if (event->settled_gen > book->settled_gen && event->settled_gen <= book->gen) book->settled_gen = event->settled_gen;
    if (place >= RECIPES_DRAINED_NIGHTS || book->nights[place].night != event->night) return;
    slot = &book->nights[place];
    count_up(slot->sent != 0 ? &book->resent : &book->sent);
    slot->pending = 0;
    slot->sent = 1;
    slot->sent_gen = event->gen;
}

void recipes_drained_book_on_started(recipes_drained_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}

void recipes_drained_book_on_clock_tick(recipes_drained_book *book, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}

void recipes_drained_book_on_clock_wake(recipes_drained_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}
