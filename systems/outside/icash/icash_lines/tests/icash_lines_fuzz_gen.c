#include <string.h>

#include "systems/outside/icash/icash_lines/tests/icash_lines_fuzz.h"

enum { FLAW_NONE, FLAW_EXPONENT, FLAW_NO_PRICE, FLAW_TWO_STATUSES, FLAW_COMMA, FLAWS };
enum { INVENTORY_MOST = 21, PLACES_DRAWN = 8, STATUS_WORDS = 3 };

static const int64_t generated_complete_utc = 1767992472;
static const uint32_t place_powers[] = {1, 10, 100, 1000, 10000, 100000, 1000000, 10000000};
static const char *const status_words[STATUS_WORDS] = {"NORMAL", "DELETED", "Odd"};
static const uint8_t status_values[STATUS_WORDS] = {1, 2, 5};

typedef struct gen_line {
    fuzz_decimal quantity;
    fuzz_decimal price;
    uint8_t inventory_bytes;
    uint8_t status_pick;
    uint8_t flaw;
    bool bare;
} gen_line;

static uint32_t draw_wide(fuzz_source *source) {
    uint32_t value = icash_lines_fuzz_byte(source);
    value = (value << 8) | icash_lines_fuzz_byte(source);
    return (value << 8) | icash_lines_fuzz_byte(source);
}

static uint64_t draw_whole(fuzz_source *source, uint64_t near) {
    uint8_t mode = icash_lines_fuzz_byte(source) % 4u;
    if (mode == 0) return icash_lines_fuzz_byte(source) % 10u;
    if (mode == 1) return (uint64_t)icash_lines_fuzz_byte(source) * 7u;
    if (mode == 2) return near - 10u + icash_lines_fuzz_byte(source) % 21u;
    return draw_wide(source) % 2000000u;
}

static void draw_decimal(fuzz_source *source, fuzz_decimal *decimal, uint64_t near) {
    decimal->negative = (icash_lines_fuzz_byte(source) & 3u) == 0;
    decimal->places = fuzz_below(source, PLACES_DRAWN);
    decimal->whole = draw_whole(source, near);
    decimal->fraction = draw_wide(source) % place_powers[decimal->places];
}

static void draw_line(fuzz_source *source, gen_line *line) {
    uint8_t flaw = icash_lines_fuzz_byte(source);
    draw_decimal(source, &line->quantity, (icash_lines_fuzz_byte(source) & 1u) == 0 ? 1000u : 100u);
    draw_decimal(source, &line->price, (icash_lines_fuzz_byte(source) & 1u) == 0 ? 1000000u : 100000u);
    line->inventory_bytes = fuzz_below(source, INVENTORY_MOST + 1);
    line->status_pick = fuzz_below(source, STATUS_WORDS);
    line->flaw = FLAW_NONE;
    if ((flaw & 15u) == 15u) line->flaw = fuzz_below(source, FLAWS - 1);
    if ((flaw & 15u) == 15u) line->flaw++;
    line->bare = (icash_lines_fuzz_byte(source) & 1u) == 1u;
}

static void put_quantity(fuzz_doc *doc, const gen_line *line) {
    fuzz_put(doc, ",\"OperationSaleItemPMUQuantity\":");
    if (line->flaw == FLAW_COMMA) {
        fuzz_put(doc, "\"1,5\"");
        return;
    }
    if (line->flaw != FLAW_EXPONENT) {
        fuzz_put_decimal(doc, &line->quantity, !line->bare);
        return;
    }
    fuzz_put_decimal(doc, &line->quantity, false);
    fuzz_put(doc, "e0");
}

static void put_line(fuzz_doc *doc, const gen_line *line, bool first) {
    char inventory[INVENTORY_MOST + 1];
    memset(inventory, 'K', sizeof inventory);
    inventory[line->inventory_bytes] = 0;
    fuzz_put(doc, first ? "{\"OperationSaleItemStatus\":\"" : ",{\"OperationSaleItemStatus\":\"");
    fuzz_put(doc, status_words[line->status_pick]);
    fuzz_put(doc, line->flaw == FLAW_TWO_STATUSES ? "\",\"OperationSaleItemStatus\":\"NORMAL\"" : "\"");
    fuzz_put(doc, ",\"SaleItemInventoryID\":\"");
    fuzz_put(doc, inventory);
    fuzz_put(doc, "\",\"SaleItemBarcodes\":[\"1\",{\"a\":[]}]");
    put_quantity(doc, line);
    if (line->flaw != FLAW_NO_PRICE) {
        fuzz_put(doc, ",\"OperationSaleItemPrice\":");
        fuzz_put_decimal(doc, &line->price, !line->bare);
    }
    fuzz_put(doc, "}");
}

static bool within(int64_t value, int64_t most) {
    return value <= most && value >= -most;
}

static bool line_flawless(const gen_line *line) {
    if (line->flaw != FLAW_NONE || line->quantity.places > 6 || line->price.places > 6) return false;
    if (line->inventory_bytes == 0 || line->inventory_bytes >= ICASH_LINES_INVENTORY_BYTES) return false;
    return within(fuzz_model_round(&line->quantity, 3), 1000000) && within(fuzz_model_round(&line->price, 2), 100000000);
}

static bool expect_line(const gen_line *line, icash_lines_line *kept) {
    int64_t cents = 0;
    bool fits = line->inventory_bytes < ICASH_LINES_INVENTORY_BYTES;
    memset(kept, 0, sizeof *kept);
    memset(kept->inventory, 'K', fits ? line->inventory_bytes : 0u);
    kept->status = status_values[line->status_pick];
    if (!line_flawless(line)) return false;
    if (!fuzz_to_i32(fuzz_model_round(&line->quantity, 3), &kept->quantity_milli)) return false;
    if (!fuzz_to_i32(fuzz_model_round(&line->price, 2), &kept->unit_cents)) return false;
    if (!fuzz_model_line_cents(&line->quantity, &line->price, &cents) || !within(cents, 1000000000)) return false;
    return fuzz_to_i32(cents, &kept->line_cents);
}

static void put_head(fuzz_doc *doc, uint32_t operation) {
    doc->bytes = 0;
    fuzz_put(doc, "{\"status\":1,\"data\":{\"OperationID\":");
    fuzz_put_number(doc, operation);
    fuzz_put(doc, ",\"OperationStatus\":\"NORMAL\",\"OperationType\":\"Sell\",\"OperationCashRegisterID\":2,");
    fuzz_put(doc, "\"OperationCompleteDate\":\"2026-01-09 23:01:12\",\"OperationSaleItems\":[");
}

static void expect_head(fuzz_expected *expected, uint32_t operation, uint8_t count) {
    icash_lines_receipt *receipt = &expected->receipt;
    receipt->operation = operation;
    receipt->cash_register = 2;
    receipt->complete_utc = generated_complete_utc;
    receipt->status = 1;
    receipt->kind = 1;
    receipt->count = count;
    receipt->more = count > ICASH_LINES_MAX;
}

void fuzz_generate(fuzz_source *source, fuzz_doc *doc, fuzz_expected *expected) {
    uint32_t operation = 1u + draw_wide(source);
    uint8_t count = fuzz_below(source, FUZZ_LINES_MOST + 1);
    bool good = true;
    gen_line line;
    icash_lines_line kept;
    memset(expected, 0, sizeof *expected);
    put_head(doc, operation);
    expect_head(expected, operation, count);
    for (uint8_t index = 0; index < count; index++) {
        draw_line(source, &line);
        put_line(doc, &line, index == 0);
        good = expect_line(&line, &kept) && good;
        if (index < ICASH_LINES_MAX) memcpy(&expected->receipt.lines[index], &kept, sizeof kept);
    }
    fuzz_put(doc, "]}}");
    expected->result = good ? ICASH_LINES_OK : ICASH_LINES_BAD_ANSWER;
    if (!good) memset(&expected->receipt, 0, sizeof expected->receipt);
}
