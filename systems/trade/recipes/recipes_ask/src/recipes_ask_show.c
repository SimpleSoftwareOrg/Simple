#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum { MILLI = 1000, DECIMAL_BASE = 10, AMOUNT_BYTES = 32 };

static const char recipes_ask_digits[] = "0123456789";

void recipes_ask_line(rows *builder, const char *literal) {
    rows_begin(builder, RECIPES_ASK_SHAPE_LINE);
    rows_literal(builder, literal);
}

static void put_decimals(rows *builder, int64_t part) {
    char digits[AMOUNT_BYTES];
    size_t used = 0;
    if (part == 0) return;
    digits[used] = '.';
    used++;
    for (int64_t scale = MILLI / DECIMAL_BASE; scale > 0 && part > 0; scale /= DECIMAL_BASE) {
        digits[used] = recipes_ask_digits[part / scale];
        used++;
        part %= scale;
    }
    rows_text(builder, RECIPES_ASK_KEY_TEXT, (core_str_t){digits, used});
}

void recipes_ask_amount(rows *builder, int64_t milli) {
    int64_t whole = milli / MILLI;
    int64_t part = milli % MILLI;
    if (milli < 0) {
        rows_literal(builder, "-");
        whole = -whole;
        part = -part;
    }
    rows_signed(builder, RECIPES_ASK_KEY_NUMBER, whole);
    put_decimals(builder, part);
}

size_t recipes_ask_name_bytes(const char *name) {
    size_t bytes = 0;
    while (bytes < RECIPES_KEEP_NAME_BYTES && name[bytes] != 0) bytes++;
    return bytes;
}

void recipes_ask_name(rows *builder, const char *name) {
    size_t bytes = recipes_ask_name_bytes(name);
    if (bytes == 0u) {
        rows_literal(builder, "(no name)");
        return;
    }
    rows_text(builder, RECIPES_ASK_KEY_TEXT, (core_str_t){name, bytes});
}

static void put_category(rows *builder, const recipes_book *book, const recipes_item *item) {
    const recipes_category *category = item->group_count > 0u ? recipes_book_category(book, item->groups[0]) : NULL;
    rows_literal(builder, " | ");
    if (category == NULL) {
        rows_literal(builder, "(no category)");
        return;
    }
    recipes_ask_name(builder, category->name);
}

void recipes_ask_item_head(rows *builder, const recipes_book *book, uint32_t product) {
    const recipes_item *item = recipes_book_item(book, product);
    rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, product);
    rows_literal(builder, " | ");
    if (item == NULL) {
        rows_literal(builder, "(not on the POS menu)");
        return;
    }
    recipes_ask_name(builder, item->name);
    put_category(builder, book, item);
}

const char *recipes_ask_unit_word(uint8_t unit, int64_t milli) {
    if (unit == RECIPES_UNIT_ML) return " ml";
    if (unit != RECIPES_UNIT_PIECE) return " (no unit)";
    return milli == MILLI ? " piece" : " pieces";
}

void recipes_ask_size_text(rows *builder, const trade_drain_size *size) {
    if (size == NULL) {
        rows_literal(builder, "no size");
        return;
    }
    rows_literal(builder, size->unit == RECIPES_UNIT_ML ? "bottle " : "pack ");
    recipes_ask_amount(builder, size->size_milli);
    rows_literal(builder, recipes_ask_unit_word(size->unit, size->size_milli));
}

core_str_t recipes_ask_article_name(const recipes_link *link) {
    size_t bytes = 0;
    while (bytes < sizeof link->name && link->name[bytes] != 0) bytes++;
    return (core_str_t){link->name, bytes};
}

core_str_t recipes_ask_article_code(const recipes_link *link) {
    size_t bytes = 0;
    while (bytes < sizeof link->code && link->code[bytes] != 0) bytes++;
    return (core_str_t){link->code, bytes};
}

static void put_article(rows *builder, const recipes_link *link) {
    core_str_t name = recipes_ask_article_name(link);
    if (name.len == 0u) {
        rows_literal(builder, "supplier article ");
        rows_text(builder, RECIPES_ASK_KEY_TEXT, recipes_ask_article_code(link));
        return;
    }
    rows_text(builder, RECIPES_ASK_KEY_TEXT, name);
    rows_literal(builder, " (");
    rows_text(builder, RECIPES_ASK_KEY_TEXT, recipes_ask_article_code(link));
    rows_literal(builder, ")");
}

void recipes_ask_stock_name(rows *builder, const recipes_book *book, uint32_t stock) {
    const recipes_item *item = recipes_book_item(book, stock);
    const recipes_link *link = item == NULL ? recipes_book_link(book, stock) : NULL;
    if (link != NULL) put_article(builder, link);
    else recipes_ask_name(builder, item == NULL ? "" : item->name);
}

void recipes_ask_part(rows *builder, const recipes_book *book, const trade_drain_part *part) {
    trade_drain_size pack = recipes_book_pack(book, part->stock);
    recipes_ask_amount(builder, part->amount_milli);
    rows_literal(builder, recipes_ask_unit_word(pack.unit, part->amount_milli));
    rows_literal(builder, " ");
    recipes_ask_stock_name(builder, book, part->stock);
    rows_literal(builder, " (");
    rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, part->stock);
    rows_literal(builder, ")");
}

void recipes_ask_parts(rows *builder, const recipes_book *book, const trade_drain_recipe *recipe) {
    uint32_t count = recipe->count < RECIPES_PARTS_MAX ? recipe->count : RECIPES_PARTS_MAX;
    if (count == 0u) {
        rows_literal(builder, "uses no stock");
        return;
    }
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0u) rows_literal(builder, "; ");
        recipes_ask_part(builder, book, &recipe->parts[index]);
    }
}
