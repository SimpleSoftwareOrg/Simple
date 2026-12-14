#include <string.h>

#include "systems/outside/icash/icash_lines/src/icash_lines_part.h"

enum { LINE_STATUS, LINE_INVENTORY, LINE_QUANTITY, LINE_PRICE, LINE_KEYS };

static const char *const line_keys[LINE_KEYS] = {
    "OperationSaleItemStatus", "SaleItemInventoryID", "OperationSaleItemPMUQuantity", "OperationSaleItemPrice"};

static const uint32_t every_line_key = (1u << LINE_KEYS) - 1u;
static const int64_t micro_per_milli = 1000;
static const int64_t micro_per_cent = 10000;
static const unsigned char first_printable = 0x20;

static bool within(int64_t value, int64_t most) {
    return value <= most && value >= -most;
}

static bool take_inventory(lines_run *run, jpull_kind_t kind) {
    core_str_t text;
    if (!icash_lines_string(&run->reader, kind, &text)) return false;
    if (text.len == 0 || text.len >= ICASH_LINES_INVENTORY_BYTES) return false;
    for (size_t place = 0; place < text.len; place++) {
        if ((unsigned char)text.ptr[place] < first_printable) return false;
    }
    memcpy(run->line.inventory, text.ptr, text.len);
    return true;
}

static bool take_quantity(lines_run *run, jpull_kind_t kind) {
    core_str_t text;
    int64_t milli;
    if (!icash_lines_scalar(&run->reader, kind, &text) || !icash_lines_micro(text, &run->quantity_micro)) return false;
    milli = icash_lines_round(run->quantity_micro, micro_per_milli);
    return within(milli, ICASH_LINES_QUANTITY_MILLI_MAX) && icash_lines_to_i32(milli, &run->line.quantity_milli);
}

static bool take_price(lines_run *run, jpull_kind_t kind) {
    core_str_t text;
    int64_t cents;
    if (!icash_lines_scalar(&run->reader, kind, &text) || !icash_lines_micro(text, &run->price_micro)) return false;
    cents = icash_lines_round(run->price_micro, micro_per_cent);
    return within(cents, ICASH_LINES_PRICE_CENTS_MAX) && icash_lines_to_i32(cents, &run->line.unit_cents);
}

static bool take_line_field(lines_run *run, uint8_t key, jpull_kind_t kind) {
    core_str_t text;
    if (key == LINE_INVENTORY) return take_inventory(run, kind);
    if (key == LINE_QUANTITY) return take_quantity(run, kind);
    if (key == LINE_PRICE) return take_price(run, kind);
    if (!icash_lines_string(&run->reader, kind, &text)) return false;
    run->line.status = icash_lines_status_of(text);
    return true;
}

static bool line_members(lines_run *run, uint32_t *seen) {
    for (;;) {
        jpull_kind_t kind = icash_lines_reader_next(&run->reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = icash_lines_key_index(&run->reader, line_keys, LINE_KEYS);
        if (key < LINE_KEYS && !icash_lines_take_key(seen, key)) run->bad = true;
        kind = icash_lines_reader_next(&run->reader);
        if (key < LINE_KEYS && !take_line_field(run, key, kind)) run->bad = true;
        if (!icash_lines_reader_skip(&run->reader, kind)) return false;
    }
}

static void keep_line(lines_run *run, uint32_t seen) {
    icash_lines_receipt *receipt = run->receipt;
    int64_t cents = 0;
    bool priced = icash_lines_product_cents(run->quantity_micro, run->price_micro, &cents);
    bool fits = priced && within(cents, ICASH_LINES_LINE_CENTS_MAX) && icash_lines_to_i32(cents, &run->line.line_cents);
    if (seen != every_line_key || !fits) run->bad = true;
    if (receipt->count < ICASH_LINES_MAX) memcpy(&receipt->lines[receipt->count], &run->line, sizeof run->line);
    else receipt->more = true;
    if (receipt->count < UINT16_MAX) receipt->count++;
}

static bool line_object(lines_run *run, jpull_kind_t kind) {
    uint32_t seen = 0;
    if (kind != JP_BEGIN_OBJ) {
        run->bad = true;
        return icash_lines_reader_skip(&run->reader, kind);
    }
    memset(&run->line, 0, sizeof run->line);
    run->quantity_micro = 0;
    run->price_micro = 0;
    if (!line_members(run, &seen)) return false;
    keep_line(run, seen);
    return true;
}

bool icash_lines_items(lines_run *run, jpull_kind_t kind) {
    if (kind == JP_NULL) return true;
    if (kind != JP_BEGIN_ARR) {
        run->bad = true;
        return icash_lines_reader_skip(&run->reader, kind);
    }
    for (;;) {
        kind = icash_lines_reader_next(&run->reader);
        if (kind == JP_END_ARR) return true;
        if (!line_object(run, kind)) return false;
    }
}
