#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/supply/supply_ask/src/supply_ask_glue.h"

static const char *const set_keys[] = {"eik", "name"};

static const args_field eik_field = {.name = "eik", .missing = "eik: required; give the supplier's EIK, 9 or 13 digits.",
                                     .wrong = "eik: give the supplier's EIK, 9 or 13 digits.",
                                     .bad = "eik: give the supplier's EIK, 9 or 13 digits.", .low = 1, .high = 64};
static const args_field name_field = {.name = "name", .missing = "name: required.",
                                      .wrong = "name: give 1 to 48 bytes of text without line breaks.",
                                      .bad = "name: give 1 to 48 bytes of text without line breaks.", .low = 1, .high = SUPPLY_NAME_BYTES};

static void fill_supplier(rows *builder, const supply_supplier *supplier) {
    supply_ask_chars(builder, supplier->eik, sizeof supplier->eik);
    rows_literal(builder, " | ");
    supply_ask_chars(builder, supplier->name, sizeof supplier->name);
    rows_literal(builder, " | ");
    rows_unsigned(builder, SUPPLY_ASK_KEY_NUMBER, supplier->article_count);
    rows_literal(builder, supplier->article_count == 1u ? " article\n" : " articles\n");
}

static void fill_list(rows *builder, const void *subject) {
    const supply_book *book = subject;
    uint32_t count = book->supplier_count < SUPPLY_KEEP_SUPPLIERS ? book->supplier_count : SUPPLY_KEEP_SUPPLIERS;
    if (count == 0u) supply_ask_line(builder, "No suppliers yet; add one with set_supplier.\n");
    for (uint32_t index = 0; index < count; index++) {
        rows_begin(builder, SUPPLY_ASK_SHAPE_LINE);
        fill_supplier(builder, &book->suppliers[index]);
    }
}

void supply_ask_suppliers(const supply_ask_run *run) {
    supply_ask_known(run, NULL, 0);
    if (supply_ask_refused(run)) return;
    supply_ask_reply(run, fill_list, run->book, 0);
}

static void fill_set(rows *builder, const void *subject) {
    const supply_supplier_set *event = subject;
    supply_ask_line(builder, "Supplier set: ");
    supply_ask_chars(builder, event->eik, sizeof event->eik);
    rows_literal(builder, " | ");
    supply_ask_chars(builder, event->name, sizeof event->name);
    rows_literal(builder, "\n");
}

void supply_ask_set_supplier(const supply_ask_run *run) {
    supply_supplier_set event;
    memset(&event, 0, sizeof event);
    supply_ask_known(run, set_keys, sizeof set_keys / sizeof set_keys[0]);
    supply_ask_eik(run->reader, &eik_field, event.eik);
    supply_ask_text(run->reader, &name_field, event.name, sizeof event.name);
    if (!args_failing(run->reader) && supply_book_supplier(run->book, event.eik) == NULL &&
        run->book->supplier_count >= SUPPLY_KEEP_SUPPLIERS) {
        args_fail(run->reader, "the supplier list is full: 4 suppliers.");
    }
    if (supply_ask_refused(run) || supply_ask_nobody(run)) return;
    supply_ask_emit_supplier_set(run->out, &event);
    supply_ask_reply(run, fill_set, &event, 0);
}
