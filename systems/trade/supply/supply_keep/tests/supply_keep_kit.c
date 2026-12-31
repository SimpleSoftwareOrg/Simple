#include "systems/trade/supply/supply_keep/tests/supply_keep_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/base/core/narrow.h"

enum { ROOM = 4096 };

static supply_keep_state state;
static _Alignas(8) unsigned char payload[ROOM];

supply_book *kit_book(void) {
    return &state.book;
}

void supply_keep_kit_reset(void) {
    memset(&state, 0, sizeof state);
}

void kit_fold(uint16_t kind, const void *bytes, uint32_t length) {
    const ev_selector *selector = &supply_keep_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1};
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind && length >= fold->least) fold->fold(&state, &head, bytes);
    }
}

static void put_text(char *field, size_t room, const char *text) {
    size_t length = strlen(text);
    memcpy(field, text, length < room ? length : room);
}

void kit_supplier(const char *eik, const char *name) {
    supply_supplier_set event;
    memset(&event, 0, sizeof event);
    put_text(event.eik, sizeof event.eik, eik);
    put_text(event.name, sizeof event.name, name);
    kit_fold(SUPPLY_SUPPLIER_SET, &event, sizeof event);
}

void kit_article_set(const kit_article *article) {
    supply_article_set event;
    memset(&event, 0, sizeof event);
    put_text(event.eik, sizeof event.eik, article->eik);
    put_text(event.code, sizeof event.code, article->code);
    put_text(event.name, sizeof event.name, "Article");
    event.unit = article->unit;
    event.pack_milli = article->pack_milli;
    event.stock = 7;
    kit_fold(SUPPLY_ARTICLE_SET, &event, sizeof event);
}

void kit_prices(const char *eik, int32_t effective, const kit_row *rows, uint8_t count) {
    supply_prices_set event = {.source = SUPPLY_SOURCE_LIST, .count = count, .effective = effective};
    size_t bytes = sizeof event + count * sizeof(supply_price_row);
    if (bytes > ROOM) abort();
    memset(payload, 0, sizeof payload);
    put_text(event.eik, sizeof event.eik, eik);
    memcpy(payload, &event, sizeof event);
    for (uint32_t index = 0; index < count; index++) {
        supply_price_row row = {.net_pack_cents = rows[index].cents, .vat_permille = rows[index].vat_permille};
        put_text(row.code, sizeof row.code, rows[index].code);
        memcpy(payload + sizeof event + index * sizeof row, &row, sizeof row);
    }
    kit_fold(SUPPLY_PRICES_SET, payload, core_at_most_u32(bytes, ROOM));
}

void supply_keep_kit_lines(const char *eik, int32_t issued, const kit_line *lines, uint8_t count) {
    invoices_lines_set event = {.invoice = 3, .parts = 1, .count = count, .issued = issued};
    size_t bytes = sizeof event + count * sizeof(invoices_line);
    if (bytes > ROOM) abort();
    memset(payload, 0, sizeof payload);
    put_text(event.eik, sizeof event.eik, eik);
    memcpy(payload, &event, sizeof event);
    for (uint32_t index = 0; index < count; index++) {
        invoices_line line = {.quantity_milli = lines[index].quantity_milli, .net_unit_cents = lines[index].cents,
                              .vat_permille = 200, .unit = lines[index].unit};
        put_text(line.code, sizeof line.code, lines[index].code);
        put_text(line.name, sizeof line.name, "Line");
        memcpy(payload + sizeof event + index * sizeof line, &line, sizeof line);
    }
    kit_fold(TRADE_FOREIGN_INVOICES_LINES_SET, payload, core_at_most_u32(bytes, ROOM));
}

const supply_article *kit_find(const char *eik, const char *code) {
    char eik_field[SUPPLY_EIK_BYTES] = {0};
    char code_field[SUPPLY_CODE_BYTES] = {0};
    put_text(eik_field, sizeof eik_field, eik);
    put_text(code_field, sizeof code_field, code);
    return supply_book_article(supply_book_supplier(&state.book, eik_field), code_field);
}
