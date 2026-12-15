#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_scheme/src/mix_scheme_part.h"

enum { MICROS_PER_SECOND = 1000000, DAYS_BACK = 30, DAYS_AHEAD = 60 };

static core_str_t bounded(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    return (core_str_t){.ptr = text, .len = length};
}

static void put_product(rows *builder, const mix_sales_book *sales, uint32_t pos_id) {
    for (uint32_t index = 0; index < sales->item_count && index < MIX_SALES_ITEMS; index++) {
        const mix_sales_item *item = &sales->items[index];
        if (item->pos_id != pos_id || item->name[0] == 0) continue;
        rows_text(builder, MIX_SCHEME_KEY_NAME, bounded(item->name, sizeof item->name));
        return;
    }
    rows_literal(builder, "product ");
    rows_unsigned(builder, MIX_SCHEME_KEY_COUNT, pos_id);
}

static void put_row(rows *builder, const mix_sales_book *sales, const mix_scheme_row *row) {
    rows_begin(builder, MIX_SCHEME_SHAPE_LINE);
    rows_literal(builder, "  ");
    if (row->pos_id != 0u) put_product(builder, sales, row->pos_id);
    if (row->pos_id != 0u && row->price_cents != MIX_SCHEME_ANY_PRICE) rows_literal(builder, " at ");
    if (row->price_cents != MIX_SCHEME_ANY_PRICE) words_put_euro(builder, MIX_SCHEME_KEY_CENTS, row->price_cents);
    rows_literal(builder, " = ");
    rows_unsigned(builder, MIX_SCHEME_KEY_COUNT, row->visitors);
    rows_literal(builder, row->visitors == 1u ? " visitor" : " visitors");
    if (row->who[0] != 0) {
        rows_literal(builder, " (");
        rows_text(builder, MIX_SCHEME_KEY_NAME, bounded(row->who, sizeof row->who));
        rows_literal(builder, ")");
    }
    rows_literal(builder, "\n");
}

static void put_series(rows *builder, const mix_scheme_book *book, const uint8_t series[MIX_SERIES_BYTES]) {
    const mix_scheme_event *event = mix_scheme_latest(book, series, INT32_MAX);
    rows_literal(builder, "series ");
    if (event != NULL && event->name[0] != 0) {
        rows_literal(builder, "of ");
        rows_text(builder, MIX_SCHEME_KEY_NAME, bounded(event->name, sizeof event->name));
        rows_literal(builder, " ");
    }
    rows_literal(builder, "(");
    words_put_uuid(builder, MIX_SCHEME_KEY_ID, series);
    rows_literal(builder, ")");
}

static void put_key(rows *builder, const mix_scheme_book *book, const mix_scheme_set *key) {
    if (!mix_scheme_of_series(key)) {
        rows_literal(builder, "night of ");
        words_put_date(builder, MIX_SCHEME_KEY_DAY, key->night);
        return;
    }
    put_series(builder, book, key->series);
    if (key->from_night == 0) return;
    rows_literal(builder, " from ");
    words_put_date(builder, MIX_SCHEME_KEY_DAY, key->from_night);
}

static const char *after_key(const mix_scheme_set *key) {
    if (key->count > 0u) return ":\n";
    if (mix_scheme_of_series(key)) return ": none, each ticket counts as 1 visitor\n";
    return ": none of its own; the series' scheme counts if there is one, otherwise 1 visitor per ticket\n";
}

static void put_entry(rows *builder, const mix_scheme_run *run, const char *label, const mix_scheme_entry *entry) {
    rows_begin(builder, MIX_SCHEME_SHAPE_LINE);
    rows_literal(builder, label);
    put_key(builder, run->book, &entry->key);
    rows_literal(builder, after_key(&entry->key));
    for (uint32_t row = 0; row < entry->key.count && row < MIX_SCHEME_ROWS_MAX; row++) put_row(builder, run->sales, &entry->rows[row]);
}

void mix_scheme_fill_set(rows *builder, const void *subject) {
    const mix_scheme_run *run = subject;
    put_entry(builder, run, "Price scheme set, ", &run->scratch->wanted);
}

static bool lacks_scheme(const mix_scheme_book *book, uint32_t place, int32_t today) {
    const mix_scheme_event *event = &book->events[place];
    mix_scheme_set key = {.count = 0};
    memcpy(key.series, event->series, sizeof key.series);
    if (!mix_scheme_of_series(&key) || event->night < today - DAYS_BACK || event->night > today + DAYS_AHEAD) return false;
    if (mix_scheme_latest(book, event->series, today + DAYS_AHEAD) != event) return false;
    return mix_scheme_series_on(book, event->series, event->night) == NULL;
}

static void put_missing(rows *builder, const mix_scheme_run *run) {
    int32_t today = eutime_night(run->now_us / MICROS_PER_SECOND, MIX_SCHEME_UTC_OFFSET_S);
    for (uint32_t place = 0; place < run->book->event_count && place < MIX_SCHEME_EVENTS; place++) {
        if (!lacks_scheme(run->book, place, today)) continue;
        rows_begin(builder, MIX_SCHEME_SHAPE_LINE);
        rows_literal(builder, "No price scheme: ");
        put_series(builder, run->book, run->book->events[place].series);
        rows_literal(builder, ", event on ");
        words_put_date(builder, MIX_SCHEME_KEY_DAY, run->book->events[place].night);
        rows_literal(builder, "\n");
    }
}

void mix_scheme_fill_all(rows *builder, const void *subject) {
    const mix_scheme_run *run = subject;
    uint32_t shown = 0;
    for (uint32_t index = 0; index < run->book->scheme_count && index < MIX_SCHEME_SCHEMES; index++) {
        const mix_scheme_entry *entry = &run->book->schemes[index];
        if (entry->key.count == 0u && entry->key.from_night == 0) continue;
        put_entry(builder, run, "Price scheme, ", entry);
        shown++;
    }
    if (shown == 0u) {
        rows_begin(builder, MIX_SCHEME_SHAPE_LINE);
        rows_literal(builder, "No price schemes are set; each entry ticket counts as 1 visitor.\n");
    }
    put_missing(builder, run);
}
