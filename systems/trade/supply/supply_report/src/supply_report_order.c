#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

enum { PERMILLE = 1000 };

static const char too_many_text[] =
    "Failed: these nights name more than 256 stock items, or their amounts are too large to add up; ask for fewer nights.";

typedef struct supply_report_pack {
    int64_t packs;
    int64_t net_cents;
    int64_t gross_cents;
    const supply_price *price;
    bool left;
    uint8_t reserved[7];
} supply_report_pack;

typedef struct supply_report_bill {
    int64_t net_cents;
    int64_t gross_cents;
    uint32_t lines;
    uint32_t unpriced;
} supply_report_bill;

static const supply_report_item *item_of(const supply_report_scratch *scratch, const supply_article *article) {
    for (uint32_t index = 0; index < scratch->item_count && index < SUPPLY_REPORT_ITEMS; index++) {
        const supply_report_item *item = &scratch->items[index];
        if (item->stock != article->stock) continue;
        if (item->unit != SUPPLY_GOODS_NO_UNIT && item->unit != article->unit) return NULL;
        return item->amount_milli > 0 ? item : NULL;
    }
    return NULL;
}

static bool first_for_stock(const supply_supplier *supplier, uint32_t place) {
    for (uint32_t index = 0; index < place; index++) {
        if (supplier->articles[index].stock == supplier->articles[place].stock) return false;
    }
    return supplier->articles[place].stock != 0u && supplier->articles[place].pack_milli > 0;
}

static supply_report_pack packs_for(const supply_article *article, const supply_report_item *item, int32_t day) {
    supply_report_pack pack = {.packs = (item->amount_milli + article->pack_milli - 1) / article->pack_milli,
                              .price = supply_book_price_on(article, day), .left = supply_book_price_left(article, day)};
    if (pack.price == NULL) return pack;
    if (!supply_goods_mul_div(pack.packs, pack.price->net_pack_cents, 1, &pack.net_cents) ||
        !supply_goods_mul_div(pack.net_cents, PERMILLE + pack.price->vat_permille, PERMILLE, &pack.gross_cents)) {
        pack.price = NULL;
    }
    return pack;
}

static void put_article(rows *builder, const supply_article *article) {
    supply_report_line(builder, "- ");
    supply_report_chars(builder, article->code, SUPPLY_CODE_BYTES);
    rows_literal(builder, " | ");
    supply_report_chars(builder, article->name, SUPPLY_NAME_BYTES);
    rows_literal(builder, ": ");
}

static void put_line(rows *builder, const supply_article *article, const supply_report_item *item, const supply_report_pack *pack) {
    put_article(builder, article);
    rows_signed(builder, SUPPLY_REPORT_KEY_NUMBER, pack->packs);
    rows_literal(builder, pack->packs == 1 ? " pack of " : " packs of ");
    supply_report_unit(builder, article->unit, article->pack_milli);
    rows_literal(builder, " for ");
    supply_report_unit(builder, article->unit, item->amount_milli);
    rows_literal(builder, " drained, ");
    if (pack->price == NULL) {
        rows_literal(builder, pack->left ? "its price of the last night is no longer kept\n" : "no price on or before the last night\n");
        return;
    }
    supply_report_money(builder, pack->net_cents);
    rows_literal(builder, " net (");
    supply_report_money(builder, pack->price->net_pack_cents);
    rows_literal(builder, " a pack)\n");
}

static void bill_line(supply_report_bill *bill, const supply_report_pack *pack) {
    bill->lines++;
    if (pack->price == NULL) {
        bill->unpriced++;
        return;
    }
    if (!supply_goods_add(&bill->net_cents, pack->net_cents) || !supply_goods_add(&bill->gross_cents, pack->gross_cents)) {
        bill->unpriced++;
    }
}

static void put_bill(rows *builder, const supply_report_bill *bill) {
    if (bill->lines == 0u) {
        supply_report_line(builder, "Nothing to order: no drained stock item is restocked by this supplier's articles.\n");
        return;
    }
    supply_report_line(builder, "Total: ");
    supply_report_money(builder, bill->net_cents);
    rows_literal(builder, " net, ");
    supply_report_money(builder, bill->gross_cents);
    rows_literal(builder, " with VAT");
    if (bill->unpriced > 0u) {
        rows_literal(builder, "; ");
        rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, bill->unpriced);
        rows_literal(builder, bill->unpriced == 1u ? " article without a price" : " articles without a price");
    }
    rows_literal(builder, ".\n");
}

static void fill_order(rows *builder, const void *subject) {
    const supply_report_shown *shown = subject;
    const supply_supplier *supplier = shown->supplier;
    uint32_t count = supplier->article_count < SUPPLY_KEEP_ARTICLES ? supplier->article_count : SUPPLY_KEEP_ARTICLES;
    supply_report_bill bill = {0};
    supply_report_line(builder, "Restock order from ");
    supply_report_chars(builder, supplier->name, SUPPLY_NAME_BYTES);
    supply_report_span_text(builder, shown->span, shown->run->scratch->found);
    for (uint32_t index = 0; index < count; index++) {
        const supply_article *article = &supplier->articles[index];
        const supply_report_item *item = first_for_stock(supplier, index) ? item_of(shown->run->scratch, article) : NULL;
        supply_report_pack pack;
        if (item == NULL) continue;
        pack = packs_for(article, item, shown->span->until);
        put_line(builder, article, item, &pack);
        bill_line(&bill, &pack);
    }
    put_bill(builder, &bill);
}

void supply_report_order(const supply_report_run *run) {
    supply_report_span span;
    supply_report_shown shown = {.run = run, .span = &span};
    if (!supply_report_span_read(run, &span, false)) {
        supply_report_say_failure(run);
        return;
    }
    shown.supplier = supply_report_supplier_read(run);
    if (supply_report_refused(run)) return;
    if (!supply_report_collect(run, &span)) {
        supply_report_fail_text(run, too_many_text);
        return;
    }
    supply_report_reply(run, fill_order, &shown, 0);
}
