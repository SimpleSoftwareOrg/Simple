#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/trade/supply/supply_ask/src/supply_ask_glue.h"

enum { MILLI = 1000, PERMILLE_PER_PERCENT = 10, DECIMAL_BASE = 10, AMOUNT_BYTES = 32, DAY_BYTES = 16 };

static const char supply_ask_digits[] = "0123456789";

size_t supply_ask_bytes(const char *text, size_t room) {
    size_t bytes = 0;
    while (bytes < room && text[bytes] != 0) bytes++;
    return bytes;
}

void supply_ask_line(rows *builder, const char *literal) {
    rows_begin(builder, SUPPLY_ASK_SHAPE_LINE);
    rows_literal(builder, literal);
}

void supply_ask_chars(rows *builder, const char *text, size_t room) {
    size_t bytes = supply_ask_bytes(text, room);
    if (bytes == 0u) {
        rows_literal(builder, "(none)");
        return;
    }
    rows_text(builder, SUPPLY_ASK_KEY_TEXT, (core_str_t){text, bytes});
}

void supply_ask_milli(rows *builder, int64_t milli) {
    char digits[AMOUNT_BYTES];
    size_t used = 0;
    int64_t part = milli % MILLI;
    rows_signed(builder, SUPPLY_ASK_KEY_NUMBER, milli / MILLI);
    if (part <= 0) return;
    digits[used] = '.';
    used++;
    for (int64_t scale = MILLI / DECIMAL_BASE; scale > 0 && part > 0; scale /= DECIMAL_BASE) {
        digits[used] = supply_ask_digits[part / scale];
        used++;
        part %= scale;
    }
    rows_text(builder, SUPPLY_ASK_KEY_TEXT, (core_str_t){digits, used});
}

void supply_ask_permille(rows *builder, uint16_t permille) {
    char digits[2] = {'.', supply_ask_digits[permille % PERMILLE_PER_PERCENT]};
    rows_unsigned(builder, SUPPLY_ASK_KEY_NUMBER, permille / PERMILLE_PER_PERCENT);
    if (permille % PERMILLE_PER_PERCENT != 0u) rows_text(builder, SUPPLY_ASK_KEY_TEXT, (core_str_t){digits, sizeof digits});
    rows_literal(builder, "%");
}

void supply_ask_day(rows *builder, int32_t day) {
    char text[DAY_BYTES];
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    rows_text(builder, SUPPLY_ASK_KEY_TEXT, (core_str_t){text, bytes});
}

void supply_ask_pack(rows *builder, const supply_article *article) {
    rows_literal(builder, "pack ");
    supply_ask_milli(builder, article->pack_milli);
    rows_literal(builder, article->unit == SUPPLY_UNIT_ML ? " ml" : " pieces");
}

void supply_ask_price(rows *builder, const supply_price *price) {
    if (price == NULL) {
        rows_literal(builder, "no price");
        return;
    }
    rows_cents(builder, SUPPLY_ASK_KEY_NUMBER, price->net_pack_cents);
    rows_literal(builder, " EUR net, VAT ");
    supply_ask_permille(builder, price->vat_permille);
    rows_literal(builder, ", from ");
    supply_ask_day(builder, price->effective);
    rows_literal(builder, price->source == SUPPLY_SOURCE_INVOICE ? " (invoice)" : " (price list)");
}

static void fill_more(rows *builder, uint32_t next) {
    supply_ask_line(builder, "More: offset ");
    rows_unsigned(builder, SUPPLY_ASK_KEY_NUMBER, next);
    rows_literal(builder, "\n");
}

void supply_ask_fill_page(rows *builder, const void *subject) {
    const supply_ask_page *page = subject;
    uint32_t count = page->supplier->article_count < SUPPLY_KEEP_ARTICLES ? page->supplier->article_count : SUPPLY_KEEP_ARTICLES;
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        const supply_article *article = &page->supplier->articles[index];
        if (page->priced_only && article->price_count == 0u) continue;
        seen++;
        if (seen <= page->offset) continue;
        if (rows_shown(builder) > SUPPLY_ASK_PAGE_BYTES) {
            fill_more(builder, seen - 1u);
            return;
        }
        page->fill(builder, article);
    }
    if (seen <= page->offset) supply_ask_line(builder, page->none);
}
