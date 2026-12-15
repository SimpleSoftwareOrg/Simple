#include <string.h>

#include "systems/trade/supply/supply_nights/src/supply_nights_part.h"

enum { LINE_BYTES = sizeof(recipes_drained_stock) };

static void count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static uint32_t kept_count(const supply_nights_book *book) {
    return book->count < SUPPLY_NIGHTS ? book->count : SUPPLY_NIGHTS;
}

static uint32_t find_place(const supply_nights_book *book, int32_t night) {
    uint32_t count = kept_count(book);
    for (uint32_t index = 0; index < count; index++) {
        if (book->nights[index].night == night) return index;
    }
    return SUPPLY_NIGHTS;
}

const supply_night *supply_nights_find(const supply_nights_book *book, int32_t night) {
    uint32_t place = find_place(book, night);
    return place < SUPPLY_NIGHTS ? &book->nights[place] : NULL;
}

static uint32_t oldest_place(const supply_nights_book *book) {
    uint32_t count = kept_count(book);
    uint32_t place = 0;
    for (uint32_t index = 1; index < count; index++) {
        if (book->nights[index].night < book->nights[place].night) place = index;
    }
    return place;
}

int32_t supply_nights_oldest(const supply_nights_book *book) {
    if (kept_count(book) == 0u) return 0;
    return book->nights[oldest_place(book)].night;
}

static supply_night *place_for(supply_nights_book *book, int32_t night) {
    uint32_t place = find_place(book, night);
    if (place < SUPPLY_NIGHTS) return &book->nights[place];
    if (book->count < SUPPLY_NIGHTS) {
        book->count++;
        return &book->nights[book->count - 1u];
    }
    place = oldest_place(book);
    return book->nights[place].night < night ? &book->nights[place] : NULL;
}

void supply_nights_book_on_drained(supply_nights_book *book, const ev_head *head, const recipes_night_drained *event, ev_bytes tail) {
    supply_night *slot;
    uint16_t kept;
    (void)head;
    if (event->count > RECIPES_DRAINED_MAX || tail.len != (uint32_t)event->count * LINE_BYTES) {
        count_up(&book->refused);
        return;
    }
    slot = place_for(book, event->night);
    if (slot == NULL) {
        count_up(&book->stale);
        return;
    }
    kept = event->count < SUPPLY_NIGHT_LINES ? event->count : SUPPLY_NIGHT_LINES;
    *slot = (supply_night){.night = event->night, .count = kept, .gross_cents = event->gross_cents, .entries_milli = event->entries_milli,
                           .flags = (event->flags | (event->count > kept ? SUPPLY_NIGHT_CAPPED : 0)) & UINT8_MAX};
    memcpy(slot->lines, tail.bytes, (size_t)kept * LINE_BYTES);
    count_up(&book->kept);
}
