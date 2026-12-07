#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { BALANCE_FIELDS = 6, TXN_FIELDS = 9 };

typedef struct balance_model {
    bank_wallet_balance balance;
    bool wallet_ok, currency_ok, amount_ok, bad;
} balance_model;

typedef struct txn_model {
    bank_wallet_txn txn;
    viva_fuzz_text user;
    viva_fuzz_text counter;
    bool id_ok, created_ok, wallet_ok, type_ok, subtype_ok, amount_ok, bad;
} txn_model;

typedef void (*balance_field)(viva_fuzz_bytes *bytes, viva_fuzz_value *value, balance_model *model);
typedef void (*txn_field)(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model);

static const char *const balance_keys[BALANCE_FIELDS] = {"WalletId", "CurrencyCode", "IsPrimary",
                                                         "Amount",   "Available",    "Overdraft"};
static const char *const txn_keys[TXN_FIELDS] = {"accountTransactionId", "created", "walletId", "typeId", "subTypeId",
                                                 "amount", "targetAmount", "userDescription", "counterPart"};

static bool number_within(viva_fuzz_bytes *bytes, viva_fuzz_value *value, uint64_t most, uint64_t *number) {
    viva_fuzz_number parsed;
    viva_fuzz_number_value(bytes, value, &parsed);
    *number = parsed.ok && parsed.value <= most ? parsed.value : 0u;
    return parsed.ok && parsed.value <= most;
}

static bool balance_cents(viva_fuzz_bytes *bytes, viva_fuzz_value *value, int64_t *cents, bool *null) {
    viva_fuzz_cents parsed;
    viva_fuzz_cents_value(bytes, value, &parsed);
    *null = parsed.null;
    if (parsed.null) {
        *cents = 0;
        return true;
    }
    if (!parsed.ok || parsed.cents > BANK_BALANCE_MAX_CENTS || parsed.cents < -(int64_t)BANK_BALANCE_MAX_CENTS) return false;
    *cents = parsed.cents;
    return true;
}

static void take_wallet(viva_fuzz_bytes *bytes, viva_fuzz_value *value, balance_model *model) {
    model->wallet_ok = number_within(bytes, value, INT64_MAX, &model->balance.wallet);
}

static void take_currency(viva_fuzz_bytes *bytes, viva_fuzz_value *value, balance_model *model) {
    uint64_t number;
    model->currency_ok = number_within(bytes, value, BANK_CURRENCY_MAX, &number) && number != 0;
    model->balance.currency = model->currency_ok ? (uint16_t)number : 0u;
}

static void take_primary(viva_fuzz_bytes *bytes, viva_fuzz_value *value, balance_model *model) {
    static const char *const flags[8] = {"true", "false", "null", "true", "1", "\"true\"", "[]", "{}"};
    uint8_t pick = viva_fuzz_mode(bytes);
    uint8_t choice = pick < VIVA_FUZZ_WILD ? pick % 4u : 4u + pick % 4u;
    viva_fuzz_value_put(value, flags[choice]);
    model->balance.primary = choice == 0 || choice == 3u ? 1u : 0u;
    if (choice >= 4u) model->bad = true;
}

static void take_amount(viva_fuzz_bytes *bytes, viva_fuzz_value *value, balance_model *model) {
    bool null;
    model->amount_ok = balance_cents(bytes, value, &model->balance.amount_cents, &null);
}

static void take_available(viva_fuzz_bytes *bytes, viva_fuzz_value *value, balance_model *model) {
    bool null;
    if (!balance_cents(bytes, value, &model->balance.available_cents, &null)) model->bad = true;
}

static void take_overdraft(viva_fuzz_bytes *bytes, viva_fuzz_value *value, balance_model *model) {
    bool null;
    if (!balance_cents(bytes, value, &model->balance.overdraft_cents, &null)) model->bad = true;
}

static const balance_field balance_fields[BALANCE_FIELDS] = {take_wallet, take_currency,  take_primary,
                                                             take_amount, take_available, take_overdraft};

static bool repeat_member(viva_fuzz_bytes *bytes, viva_fuzz_row *row) {
    uint8_t pick = viva_fuzz_byte(bytes);
    uint32_t known = row->count;
    if (bytes->tame || known == 0 || (pick & 3u) != 3u) return false;
    viva_fuzz_row_add(row, row->members[(pick >> 2) % known].key, &row->members[(pick >> 2) % known].value);
    return true;
}

static void finish_row(viva_fuzz_bytes *bytes, viva_fuzz_row *row, uint8_t shape) {
    for (uint32_t place = 0; place < (shape & 3u); place++) viva_fuzz_row_extra(bytes, row);
    viva_fuzz_row_shuffle(bytes, row);
    viva_fuzz_doc_row(bytes, row);
    bytes->tame = false;
}

void viva_fuzz_balance_element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index) {
    static viva_fuzz_row row;
    static balance_model model;
    uint8_t shape = viva_fuzz_byte(bytes);
    uint32_t missing = shape >= 0xC0u ? viva_fuzz_byte(bytes) : 0u;
    bool repeated;
    memset(&model, 0, sizeof model);
    row.count = 0;
    bytes->tame = shape < 0xC0u;
    for (uint32_t field = 0; field < BALANCE_FIELDS; field++) {
        viva_fuzz_value value = {.len = 0, .overlong = false};
        if ((missing >> field) & 1u) continue;
        balance_fields[field](bytes, &value, &model);
        viva_fuzz_row_add(&row, balance_keys[field], &value);
    }
    repeated = repeat_member(bytes, &row);
    finish_row(bytes, &row, shape);
    call->puts[index] = !repeated && !model.bad && model.wallet_ok && model.balance.wallet != 0 && model.currency_ok &&
                        model.amount_ok;
    model.balance.changed_utc = call->arg.now_utc;
    if (call->puts[index]) {
        viva_fuzz_record_set(&call->records[index], OUTSIDE_FOREIGN_BANK_WALLET_PUT_BALANCE, &model.balance,
                             sizeof model.balance);
    }
}

static void take_txn_id(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    viva_fuzz_ident ident;
    viva_fuzz_uuid_value(bytes, value, &ident);
    model->id_ok = ident.ok;
    memcpy(model->txn.txn_id, ident.bytes, sizeof model->txn.txn_id);
}

static void take_created(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    viva_fuzz_time time;
    viva_fuzz_time_value(bytes, value, &time);
    model->created_ok = time.ok;
    model->txn.created_utc = time.ok ? time.utc : 0;
}

static void take_txn_wallet(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    model->wallet_ok = number_within(bytes, value, INT64_MAX, &model->txn.wallet);
}

static void take_type(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    uint64_t number;
    model->type_ok = number_within(bytes, value, UINT8_MAX, &number);
    model->txn.type = (uint8_t)number;
}

static void take_subtype(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    uint64_t number;
    model->subtype_ok = number_within(bytes, value, UINT16_MAX, &number);
    model->txn.subtype = (uint16_t)number;
}

static void take_txn_amount(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    bool null;
    model->amount_ok = balance_cents(bytes, value, &model->txn.amount_cents, &null) && !null;
}

static void take_target(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    bool null;
    if (!balance_cents(bytes, value, &model->txn.balance_after_cents, &null)) model->bad = true;
}

static void take_user(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    viva_fuzz_text_value(bytes, value, &model->user);
}

static void take_counter(viva_fuzz_bytes *bytes, viva_fuzz_value *value, txn_model *model) {
    viva_fuzz_text_value(bytes, value, &model->counter);
}

static const txn_field txn_fields[TXN_FIELDS] = {take_txn_id, take_created,    take_txn_wallet,
                                                 take_type,   take_subtype,    take_txn_amount,
                                                 take_target, take_user,       take_counter};

static void txn_text(txn_model *model) {
    bool cut;
    size_t length = 0;
    if (model->user.string) length = viva_fuzz_clean_text(&model->user, model->txn.text, sizeof model->txn.text, &cut);
    model->txn.text_len = (uint8_t)length;
    if (length > 0) return;
    if (model->counter.string) length = viva_fuzz_clean_text(&model->counter, model->txn.text, sizeof model->txn.text, &cut);
    model->txn.text_len = (uint8_t)length;
}

static bool txn_ok(const txn_model *model, bool repeated) {
    if (repeated || model->bad || !model->id_ok || !model->created_ok || !model->wallet_ok) return false;
    return model->txn.wallet != 0 && model->type_ok && model->subtype_ok && model->amount_ok;
}

void viva_fuzz_txn_element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index) {
    static viva_fuzz_row row;
    static txn_model model;
    uint8_t shape = viva_fuzz_byte(bytes);
    uint32_t missing = shape >= 0xC0u ? viva_fuzz_u32(bytes) : 0u;
    bool repeated;
    memset(&model, 0, sizeof model);
    row.count = 0;
    bytes->tame = shape < 0xC0u;
    for (uint32_t field = 0; field < TXN_FIELDS; field++) {
        viva_fuzz_value value = {.len = 0, .overlong = false};
        if ((missing >> (field * 3u)) & 1u) continue;
        txn_fields[field](bytes, &value, &model);
        viva_fuzz_row_add(&row, txn_keys[field], &value);
    }
    repeated = repeat_member(bytes, &row);
    finish_row(bytes, &row, shape);
    call->puts[index] = txn_ok(&model, repeated);
    txn_text(&model);
    if (call->puts[index]) {
        viva_fuzz_record_set(&call->records[index], OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, &model.txn, sizeof model.txn);
    }
}
