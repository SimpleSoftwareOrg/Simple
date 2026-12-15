#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

enum { MILLI = 1000, DECIMAL_BASE = 10, AMOUNT_BYTES = 32, DAY_TEXT_BYTES = 16 };

static const char supply_report_digits[] = "0123456789";

void supply_report_line(rows *builder, const char *literal) {
    rows_begin(builder, SUPPLY_REPORT_SHAPE_LINE);
    rows_literal(builder, literal);
}

static void put_decimals(rows *builder, int64_t part) {
    char digits[AMOUNT_BYTES];
    size_t used = 0;
    if (part == 0) return;
    digits[used] = '.';
    used++;
    for (int64_t scale = MILLI / DECIMAL_BASE; scale > 0 && part > 0; scale /= DECIMAL_BASE) {
        digits[used] = supply_report_digits[part / scale];
        used++;
        part %= scale;
    }
    rows_text(builder, SUPPLY_REPORT_KEY_TEXT, (core_str_t){digits, used});
}

void supply_report_milli(rows *builder, int64_t milli) {
    int64_t whole = milli / MILLI;
    int64_t part = milli % MILLI;
    if (milli < 0) {
        rows_literal(builder, "-");
        whole = -whole;
        part = -part;
    }
    rows_signed(builder, SUPPLY_REPORT_KEY_NUMBER, whole);
    put_decimals(builder, part);
}

void supply_report_unit(rows *builder, uint8_t unit, int64_t milli) {
    supply_report_milli(builder, milli);
    if (unit == RECIPES_UNIT_ML) rows_literal(builder, " ml");
    else if (unit == RECIPES_UNIT_PIECE) rows_literal(builder, milli == MILLI ? " piece" : " pieces");
    else rows_literal(builder, " (no unit)");
}

void supply_report_day(rows *builder, int32_t day) {
    char text[DAY_TEXT_BYTES];
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    rows_text(builder, SUPPLY_REPORT_KEY_TEXT, (core_str_t){text, bytes});
}

void supply_report_chars(rows *builder, const char *text, size_t room) {
    size_t bytes = 0;
    while (bytes < room && text[bytes] != 0) bytes++;
    if (bytes == 0u) {
        rows_literal(builder, "(no name)");
        return;
    }
    rows_text(builder, SUPPLY_REPORT_KEY_TEXT, (core_str_t){text, bytes});
}

static const supply_article *article_for(const supply_book *book, uint32_t stock) {
    uint32_t suppliers = book->supplier_count < SUPPLY_KEEP_SUPPLIERS ? book->supplier_count : SUPPLY_KEEP_SUPPLIERS;
    for (uint32_t index = 0; index < suppliers; index++) {
        const supply_supplier *supplier = &book->suppliers[index];
        uint32_t count = supplier->article_count < SUPPLY_KEEP_ARTICLES ? supplier->article_count : SUPPLY_KEEP_ARTICLES;
        for (uint32_t place = 0; place < count; place++) {
            if (supplier->articles[place].stock == stock) return &supplier->articles[place];
        }
    }
    return NULL;
}

bool supply_report_stock_name(rows *builder, const supply_book *book, uint32_t stock) {
    const supply_article *article = article_for(book, stock);
    rows_literal(builder, "stock ");
    rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, stock);
    if (article == NULL) {
        rows_literal(builder, " (no supplier article: add one with set_article to see its name and price)");
        return false;
    }
    rows_literal(builder, " | ");
    supply_report_chars(builder, article->name, SUPPLY_NAME_BYTES);
    return true;
}

void supply_report_money(rows *builder, int64_t cents) {
    rows_cents(builder, SUPPLY_REPORT_KEY_CENTS, cents);
    rows_literal(builder, " EUR");
}

void supply_report_span_head(rows *builder, const supply_report_span *span, uint32_t found, const char *head) {
    supply_report_line(builder, head);
    supply_report_span_text(builder, span, found);
}

void supply_report_span_text(rows *builder, const supply_report_span *span, uint32_t found) {
    if (span->one) {
        rows_literal(builder, " on the night of ");
        supply_report_day(builder, span->from);
        rows_literal(builder, found == 0u ? ": no sales are kept for it.\n" : ":\n");
        return;
    }
    rows_literal(builder, " on the nights ");
    supply_report_day(builder, span->from);
    rows_literal(builder, " to ");
    supply_report_day(builder, span->until);
    rows_literal(builder, ", ");
    rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, found);
    rows_literal(builder, found == 1u ? " night with sales" : " nights with sales");
    rows_literal(builder, found == 0u ? ".\n" : ":\n");
}

static void put_count(rows *builder, uint32_t nights, const char *text) {
    supply_report_line(builder, "");
    rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, nights);
    rows_literal(builder, nights == 1u ? " night" : " nights");
    rows_literal(builder, text);
}

void supply_report_notes(rows *builder, const supply_report_scratch *scratch) {
    if (scratch->older > 0u) put_count(builder, scratch->older, " not counted: older than the 256 nights with sales that are kept.\n");
    if (scratch->partial > 0u) put_count(builder, scratch->partial, " with stock lines left out (too many products or too large amounts).\n");
}
