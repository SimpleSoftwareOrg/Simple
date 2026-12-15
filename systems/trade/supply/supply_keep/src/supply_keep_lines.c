#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/supply/supply_keep/src/supply_keep_part.h"

enum { LINE_BYTES = sizeof(invoices_line), MILLI = 1000, MILLI_LITRE = 1000000, HALF = 2 };

static bool scaled(int64_t cents, int64_t times, int64_t per, int32_t *pack_cents) {
    int64_t product = cents * times;
    int64_t result = (product + per / HALF) / per;
    if (result < 0 || result > SUPPLY_PRICE_CENTS_MAX) return false;
    *pack_cents = result & INT32_MAX;
    return true;
}

static bool pack_price(const supply_article *article, const invoices_line *line, int32_t *pack_cents) {
    bool bottles = article->unit == SUPPLY_UNIT_ML;
    if (line->unit == INVOICES_UNIT_PACK || (line->unit == INVOICES_UNIT_PIECE && bottles)) {
        return scaled(line->net_unit_cents, 1, 1, pack_cents);
    }
    if (line->unit == INVOICES_UNIT_PIECE) return scaled(line->net_unit_cents, article->pack_milli, MILLI, pack_cents);
    if (line->unit == INVOICES_UNIT_LITRE && bottles) return scaled(line->net_unit_cents, article->pack_milli, MILLI_LITRE, pack_cents);
    return false;
}

static void observe(supply_book *book, supply_supplier *supplier, int32_t issued, const invoices_line *line) {
    char code[SUPPLY_CODE_BYTES];
    supply_article *article = NULL;
    supply_price price = {.effective = issued, .vat_permille = line->vat_permille, .source = SUPPLY_SOURCE_INVOICE};
    memcpy(code, line->code, sizeof code);
    if (line->quantity_milli > 0 && line->net_unit_cents > 0 && line->vat_permille <= SUPPLY_VAT_PERMILLE_MAX) {
        article = supply_keep_article(supplier, code);
    }
    if (article == NULL || !pack_price(article, line, &price.net_pack_cents)) {
        supply_keep_count(&book->unmatched);
        return;
    }
    supply_keep_add_price(book, article, &price);
}

static bool lines_hold(const invoices_lines_set *event, ev_bytes tail) {
    if (event->count > INVOICES_LINES_PART_MAX || tail.len != (uint32_t)event->count * LINE_BYTES) return false;
    return event->issued >= SUPPLY_DAY_MIN && event->issued <= SUPPLY_DAY_MAX;
}

void supply_keep_book_on_lines_set(supply_book *book, const ev_head *head, const invoices_lines_set *event, ev_bytes tail) {
    char eik[SUPPLY_EIK_BYTES];
    supply_supplier *supplier = NULL;
    (void)head;
    memcpy(eik, event->eik, sizeof eik);
    supplier = supply_keep_supplier(book, eik);
    if (supplier == NULL || !lines_hold(event, tail)) return;
    for (uint32_t index = 0; index < event->count; index++) {
        invoices_line line;
        memcpy(&line, tail.bytes + (size_t)index * LINE_BYTES, sizeof line);
        observe(book, supplier, event->issued, &line);
    }
}
