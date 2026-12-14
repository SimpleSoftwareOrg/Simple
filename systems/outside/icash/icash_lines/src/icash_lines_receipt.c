#include "systems/outside/icash/icash_lines/src/icash_lines_part.h"

enum { KEY_ID, KEY_STATUS, KEY_TYPE, KEY_COMPLETE, KEY_REGISTER, KEY_PRICE, KEY_ITEMS, RECEIPT_KEYS };

static const char *const receipt_keys[RECEIPT_KEYS] = {
    "OperationID",           "OperationStatus", "OperationType",      "OperationCompleteDate",
    "OperationCashRegisterID", "OperationPrice", "OperationSaleItems",
};

static const uint32_t required_keys = (1u << KEY_ID) | (1u << KEY_STATUS) | (1u << KEY_TYPE);
static const int64_t micro_per_cent = 10000;

static bool take_id(lines_run *run, jpull_kind_t kind) {
    core_str_t text;
    uint32_t operation = 0;
    if (!icash_lines_scalar(&run->reader, kind, &text) || !icash_text_digits(text, &operation)) return false;
    run->receipt->operation = operation;
    return operation != 0;
}

static bool take_register(lines_run *run, jpull_kind_t kind) {
    core_str_t text;
    if (kind == JP_NULL) return true;
    return icash_lines_scalar(&run->reader, kind, &text) && icash_text_digits(text, &run->receipt->cash_register);
}

static bool take_complete(lines_run *run, jpull_kind_t kind) {
    core_str_t text;
    if (kind == JP_NULL) return true;
    return icash_lines_string(&run->reader, kind, &text) && icash_lines_local_utc(text, &run->receipt->complete_utc);
}

static bool take_price(lines_run *run, jpull_kind_t kind) {
    core_str_t text;
    int64_t micro, cents;
    if (kind == JP_NULL) return true;
    if (!icash_lines_scalar(&run->reader, kind, &text) || !icash_lines_micro(text, &micro)) return false;
    cents = icash_lines_round(micro, micro_per_cent);
    if (cents > ICASH_LINES_TOTAL_CENTS_MAX || cents < -ICASH_LINES_TOTAL_CENTS_MAX) return false;
    if (!icash_lines_to_i32(cents, &run->receipt->total_cents)) return false;
    run->receipt->total_known = true;
    return true;
}

static bool take_word(lines_run *run, uint8_t key, jpull_kind_t kind) {
    core_str_t text;
    if (!icash_lines_string(&run->reader, kind, &text)) return false;
    if (key == KEY_STATUS) run->receipt->status = icash_lines_status_of(text);
    else run->receipt->kind = icash_lines_kind_of(text);
    return true;
}

static bool take_field(lines_run *run, uint8_t key, jpull_kind_t kind) {
    if (key == KEY_ID) return take_id(run, kind);
    if (key == KEY_STATUS || key == KEY_TYPE) return take_word(run, key, kind);
    if (key == KEY_COMPLETE) return take_complete(run, kind);
    if (key == KEY_REGISTER) return take_register(run, kind);
    return take_price(run, kind);
}

static bool receipt_member(lines_run *run, uint8_t key, jpull_kind_t kind) {
    if (key == KEY_ITEMS) return icash_lines_items(run, kind);
    if (key < RECEIPT_KEYS && !take_field(run, key, kind)) run->bad = true;
    return icash_lines_reader_skip(&run->reader, kind);
}

bool icash_lines_receipt_object(lines_run *run) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_lines_reader_next(&run->reader);
        uint8_t key;
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY) return false;
        key = icash_lines_key_index(&run->reader, receipt_keys, RECEIPT_KEYS);
        if (key < RECEIPT_KEYS && !icash_lines_take_key(&seen, key)) run->bad = true;
        kind = icash_lines_reader_next(&run->reader);
        if (!receipt_member(run, key, kind)) return false;
    }
    if ((seen & required_keys) != required_keys) run->bad = true;
    return true;
}
