#include <string.h>

#include "systems/trade/mix/mix_scheme/src/mix_scheme_part.h"

bool mix_scheme_of_series(const mix_scheme_set *key) {
    static const uint8_t none[MIX_SERIES_BYTES] = {0};
    return memcmp(key->series, none, sizeof none) != 0;
}

static bool takes_place(const mix_scheme_event *event) {
    return event->night != 0 && event->removed == 0u && event->status != MIX_SCHEME_CANCELLED;
}

static const mix_scheme_entry *night_entry(const mix_scheme_book *book, int32_t night) {
    for (uint32_t index = 0; index < book->scheme_count && index < MIX_SCHEME_SCHEMES; index++) {
        const mix_scheme_entry *entry = &book->schemes[index];
        if (entry->key.night == night && entry->key.count > 0u && !mix_scheme_of_series(&entry->key)) return entry;
    }
    return NULL;
}

const mix_scheme_entry *mix_scheme_series_on(const mix_scheme_book *book, const uint8_t series[MIX_SERIES_BYTES], int32_t night) {
    const mix_scheme_entry *found = NULL;
    for (uint32_t index = 0; index < book->scheme_count && index < MIX_SCHEME_SCHEMES; index++) {
        const mix_scheme_entry *entry = &book->schemes[index];
        if (!mix_scheme_of_series(&entry->key) || memcmp(entry->key.series, series, MIX_SERIES_BYTES) != 0) continue;
        if (entry->key.from_night > night) continue;
        if (found == NULL || entry->key.from_night > found->key.from_night) found = entry;
    }
    return found != NULL && found->key.count > 0u ? found : NULL;
}

mix_scheme_pick mix_scheme_on(const mix_scheme_book *book, int32_t night) {
    mix_scheme_pick pick = {.entry = night_entry(book, night), .source = MIX_SCHEME_OF_NIGHT};
    if (pick.entry != NULL) return pick;
    pick.source = MIX_SCHEME_NONE;
    for (uint32_t index = 0; index < book->event_count && index < MIX_SCHEME_EVENTS; index++) {
        const mix_scheme_event *event = &book->events[index];
        const mix_scheme_entry *entry = NULL;
        if (event->night != night || !takes_place(event)) continue;
        entry = mix_scheme_series_on(book, event->series, night);
        if (entry == NULL || entry == pick.entry) continue;
        if (pick.entry != NULL) return (mix_scheme_pick){.entry = NULL, .source = MIX_SCHEME_TWO_SERIES};
        pick = (mix_scheme_pick){.entry = entry, .source = MIX_SCHEME_OF_SERIES};
    }
    return pick;
}

static bool fits(const mix_scheme_row *row, uint32_t pos_id, int32_t unit_cents) {
    if (row->pos_id == 0u && unit_cents == 0) return false;
    if (row->pos_id != 0u && row->pos_id != pos_id) return false;
    return row->price_cents == MIX_SCHEME_ANY_PRICE || row->price_cents == unit_cents;
}

static void widen(mix_scheme_visitors *visitors, uint8_t count) {
    if (visitors->found == 0u || count < visitors->low) visitors->low = count;
    if (visitors->found == 0u || count > visitors->high) visitors->high = count;
    visitors->found = 1;
}

mix_scheme_visitors mix_scheme_count(const mix_scheme_entry *entry, uint32_t pos_id, int32_t unit_cents) {
    mix_scheme_visitors by_product = {.low = 1, .high = 1};
    mix_scheme_visitors by_price = by_product;
    for (uint32_t index = 0; index < entry->key.count && index < MIX_SCHEME_ROWS_MAX; index++) {
        const mix_scheme_row *row = &entry->rows[index];
        if (fits(row, pos_id, unit_cents)) widen(row->pos_id != 0u ? &by_product : &by_price, row->visitors);
    }
    return by_product.found != 0u ? by_product : by_price;
}

bool mix_scheme_series_known(const mix_scheme_book *book, const uint8_t series[MIX_SERIES_BYTES]) {
    return mix_scheme_latest(book, series, INT32_MAX) != NULL;
}

const mix_scheme_event *mix_scheme_latest(const mix_scheme_book *book, const uint8_t series[MIX_SERIES_BYTES], int32_t last) {
    const mix_scheme_event *found = NULL;
    for (uint32_t index = 0; index < book->event_count && index < MIX_SCHEME_EVENTS; index++) {
        const mix_scheme_event *event = &book->events[index];
        if (!takes_place(event) || event->night > last || memcmp(event->series, series, MIX_SERIES_BYTES) != 0) continue;
        if (found == NULL || event->night > found->night) found = event;
    }
    return found;
}
