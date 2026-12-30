#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

static const char too_many_text[] =
    "Failed: these nights name more than 256 stock items, or their amounts are too large to add up; ask for fewer nights.";

typedef struct supply_report_totals {
    int64_t net_cents;
    int64_t gross_cents;
    uint32_t uncosted;
    uint32_t reserved;
} supply_report_totals;

static void put_article(rows *builder, const supply_book *book, const supply_report_item *item) {
    const supply_supplier *supplier = &book->suppliers[item->supplier % SUPPLY_KEEP_SUPPLIERS];
    const supply_article *article = &supplier->articles[item->article % SUPPLY_KEEP_ARTICLES];
    rows_literal(builder, " (");
    supply_report_chars(builder, article->code, SUPPLY_CODE_BYTES);
    rows_literal(builder, " of ");
    supply_report_chars(builder, supplier->name, SUPPLY_NAME_BYTES);
    rows_literal(builder, ")");
}

static const char *reason_of(uint8_t flags, bool named) {
    if ((flags & SUPPLY_GOODS_TOO_LARGE) != 0) return " not costed: too large to cost";
    if ((flags & SUPPLY_GOODS_PRICE_LEFT) != 0) return " not costed: its price of that night is no longer kept";
    if ((flags & SUPPLY_GOODS_NO_PRICE) != 0) return " not costed: no price on or before the night";
    if (!named) return " not costed";
    return " not costed: no supplier article in its unit restocks it";
}

static void put_uncosted(rows *builder, const supply_report_item *item, bool named) {
    if ((item->flags & SUPPLY_GOODS_PRICED) == 0) {
        rows_literal(builder, ",");
        rows_literal(builder, reason_of(item->flags, named));
        return;
    }
    rows_literal(builder, "; ");
    supply_report_unit(builder, item->unit, item->unpriced_milli);
    rows_literal(builder, reason_of(item->flags, named));
}

static void fill_item(rows *builder, const supply_report_run *run, const supply_report_item *item) {
    bool named;
    supply_report_line(builder, "- ");
    named = supply_report_stock_name(builder, run->books->supply, item->stock);
    rows_literal(builder, ": ");
    supply_report_unit(builder, item->unit, item->amount_milli);
    if ((item->flags & SUPPLY_GOODS_PRICED) != 0) {
        rows_literal(builder, ", ");
        supply_report_money(builder, item->net_cents);
        rows_literal(builder, " net, ");
        supply_report_money(builder, item->gross_cents);
        rows_literal(builder, " with VAT");
        put_article(builder, run->books->supply, item);
    }
    if (item->unpriced_milli != 0 || (item->flags & SUPPLY_GOODS_PRICED) == 0) put_uncosted(builder, item, named);
    rows_literal(builder, "\n");
}

static void add_up(supply_report_totals *totals, const supply_report_item *item) {
    if (!supply_goods_add(&totals->net_cents, item->net_cents) || !supply_goods_add(&totals->gross_cents, item->gross_cents)) {
        totals->uncosted++;
    }
    if (item->unpriced_milli != 0 || (item->flags & SUPPLY_GOODS_PRICED) == 0) totals->uncosted++;
}

static void put_total(rows *builder, const supply_report_totals *totals) {
    supply_report_line(builder, "Total: ");
    supply_report_money(builder, totals->net_cents);
    rows_literal(builder, " net, ");
    supply_report_money(builder, totals->gross_cents);
    rows_literal(builder, " with VAT");
    if (totals->uncosted > 0u) {
        rows_literal(builder, "; ");
        rows_unsigned(builder, SUPPLY_REPORT_KEY_NUMBER, totals->uncosted);
        rows_literal(builder, totals->uncosted == 1u ? " stock item not fully costed" : " stock items not fully costed");
    }
    rows_literal(builder, ".\n");
}

static void fill_restock(rows *builder, const void *subject) {
    const supply_report_shown *shown = subject;
    const supply_report_scratch *scratch = shown->run->scratch;
    supply_report_totals totals = {0};
    supply_report_span_head(builder, shown->span, scratch->found, "Restock cost");
    if (scratch->found == 0u) {
        supply_report_notes(builder, scratch);
        return;
    }
    for (uint32_t index = 0; index < scratch->item_count && index < SUPPLY_REPORT_ITEMS; index++) {
        fill_item(builder, shown->run, &scratch->items[index]);
        add_up(&totals, &scratch->items[index]);
    }
    put_total(builder, &totals);
    supply_report_notes(builder, scratch);
}

void supply_report_restock(const supply_report_run *run) {
    supply_report_span span;
    supply_report_shown shown = {.run = run, .span = &span};
    if (!supply_report_span_read(run, &span, true)) {
        supply_report_say_failure(run);
        return;
    }
    if (!supply_report_collect(run, &span)) {
        supply_report_fail_text(run, too_many_text);
        return;
    }
    supply_report_reply(run, fill_restock, &shown, 0);
}
