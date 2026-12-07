#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { SALE_FIELDS = 10, TYPE_EXTRAS = 4, POOL = 4, EUR = 978 };

typedef struct sale_model {
    bank_cardpay_sale sale;
    int64_t amount;
    int64_t tip;
    int64_t commission;
    bool id_ok, time_ok, status_ok, type_ok, amount_ok, currency_ok, bad;
} sale_model;

typedef void (*sale_field)(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model);

static const char *const sale_keys[SALE_FIELDS] = {"TransactionId", "InsDate",   "StatusId",   "TransactionType",
                                                   "Amount",        "TipAmount", "Commission", "SourceTerminalId",
                                                   "ParentId",      "CurrencyCode"};
static const char *const type_extra_keys[TYPE_EXTRAS] = {"Name", "Id", "transactionTypeId", "TransactionTypeIds"};
static const char *const type_extra_values[TYPE_EXTRAS] = {"\"Card\"", "{\"TransactionTypeId\":1}", "7", "[1,{}]"};
static const uint32_t terminal_pool[POOL] = {7, 1001, 4294967295u, 0};

static void take_id(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    viva_fuzz_ident ident;
    viva_fuzz_uuid_value(bytes, value, &ident);
    model->id_ok = ident.ok;
    memcpy(model->sale.sale_id, ident.bytes, sizeof model->sale.sale_id);
}

static void take_time(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    viva_fuzz_time time;
    int32_t night;
    viva_fuzz_time_value(bytes, value, &time);
    night = time.ok ? eutime_night(time.utc, VIVA_PARSE_UTC_OFFSET_S) : 0;
    model->time_ok = time.ok && night >= BANK_DAY_MIN && night <= BANK_DAY_MAX;
    model->sale.ins_utc = model->time_ok ? time.utc : 0;
    model->sale.night = model->time_ok ? night : 0;
}

static void take_status(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    model->sale.status = viva_fuzz_status_value(bytes, value);
    model->status_ok = model->sale.status != 0;
}

static void type_object(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model, uint8_t mode) {
    static viva_fuzz_row inner;
    viva_fuzz_value number = {.len = 0, .overlong = false};
    viva_fuzz_number parsed;
    uint32_t copies = mode >= VIVA_FUZZ_WILD ? (mode >> 3) % 3u : 1u;
    inner.count = 0;
    viva_fuzz_number_value(bytes, &number, &parsed);
    for (uint32_t place = 0; place < copies; place++) viva_fuzz_row_add(&inner, "TransactionTypeId", &number);
    for (uint32_t place = 0; place < ((uint32_t)mode >> 5) % 3u; place++) {
        viva_fuzz_value extra = {.len = 0, .overlong = false};
        uint8_t pick = viva_fuzz_byte(bytes);
        viva_fuzz_value_put(&extra, type_extra_values[pick % TYPE_EXTRAS]);
        viva_fuzz_row_add(&inner, type_extra_keys[(pick >> 2) % TYPE_EXTRAS], &extra);
    }
    viva_fuzz_value_object(bytes, value, &inner);
    model->type_ok = copies > 0 && parsed.ok && parsed.value <= UINT8_MAX;
    model->sale.type = model->type_ok ? (uint8_t)parsed.value : 0;
    if (copies > 1u) model->bad = true;
}

static void take_type(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    static const char *const others[4] = {"{}", "5", "[{\"TransactionTypeId\":5}]", "null"};
    uint8_t mode = viva_fuzz_mode(bytes);
    if (mode < VIVA_FUZZ_WILD || (mode & 4u) == 0) {
        type_object(bytes, value, model, mode);
        return;
    }
    viva_fuzz_value_put(value, others[mode & 3u]);
}

static void take_amount(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    viva_fuzz_cents cents;
    viva_fuzz_cents_value(bytes, value, &cents);
    model->amount_ok = cents.ok;
    model->amount = cents.cents;
}

static bool optional_cents(viva_fuzz_bytes *bytes, viva_fuzz_value *value, int64_t *cents) {
    viva_fuzz_cents parsed;
    uint8_t mode = viva_fuzz_byte(bytes);
    if (bytes->tame && (mode & 3u) == 0) {
        viva_fuzz_value_put(value, (mode & 4u) != 0 ? "null" : "0");
        *cents = 0;
        return true;
    }
    viva_fuzz_cents_value(bytes, value, &parsed);
    *cents = parsed.ok ? parsed.cents : 0;
    return parsed.ok || parsed.null;
}

static void take_tip(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    if (!optional_cents(bytes, value, &model->tip)) model->bad = true;
}

static void take_commission(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    if (!optional_cents(bytes, value, &model->commission)) model->bad = true;
}

static void take_terminal(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    viva_fuzz_number parsed;
    uint8_t pick = viva_fuzz_byte(bytes);
    if ((pick & 3u) != 0) {
        model->sale.terminal = terminal_pool[(pick >> 2) % POOL];
        viva_fuzz_value_unsigned(value, model->sale.terminal);
        return;
    }
    viva_fuzz_number_value(bytes, value, &parsed);
    if (!parsed.null && (!parsed.ok || parsed.value > UINT32_MAX)) model->bad = true;
    model->sale.terminal = parsed.ok && parsed.value <= UINT32_MAX ? (uint32_t)parsed.value : 0u;
}

static void take_parent(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    viva_fuzz_ident parent;
    viva_fuzz_uuid_value(bytes, value, &parent);
    if (parent.ok) model->sale.flags |= BANK_SALE_HAS_PARENT;
    else if (!parent.null) model->bad = true;
}

static void take_currency(viva_fuzz_bytes *bytes, viva_fuzz_value *value, sale_model *model) {
    viva_fuzz_number parsed;
    uint8_t pick = viva_fuzz_mode(bytes);
    if (pick < VIVA_FUZZ_WILD) {
        viva_fuzz_value_put(value, (pick & 1u) != 0 ? "\"978\"" : "978");
        model->currency_ok = true;
        return;
    }
    viva_fuzz_number_value(bytes, value, &parsed);
    model->currency_ok = parsed.ok && parsed.value == EUR;
}

static const sale_field sale_fields[SALE_FIELDS] = {take_id,     take_time,       take_status,   take_type,
                                                    take_amount, take_tip,        take_commission, take_terminal,
                                                    take_parent, take_currency};

static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static bool sale_ok(const sale_model *model) {
    if (model->bad || !model->id_ok || !model->time_ok || !model->status_ok || !model->type_ok) return false;
    if (!model->amount_ok || !model->currency_ok || magnitude(model->amount) > BANK_SALE_MAX_CENTS) return false;
    if (model->tip < 0 || model->tip > magnitude(model->amount)) return false;
    return model->commission >= 0 && model->commission <= BANK_SALE_MAX_CENTS;
}

static bool till(const viva_parse_config *config, uint32_t terminal) {
    uint32_t count = config->terminal_count < VIVA_PARSE_TERMINALS_MAX ? config->terminal_count : VIVA_PARSE_TERMINALS_MAX;
    for (uint32_t place = 0; place < count; place++) {
        if (config->terminals[place] == terminal) return true;
    }
    return count == 0;
}

static void sale_expect(viva_fuzz_call *call, uint32_t index, sale_model *model, bool repeated) {
    call->puts[index] = !repeated && sale_ok(model);
    if (!call->puts[index]) return;
    model->sale.amount_cents = (int32_t)model->amount;
    model->sale.tip_cents = (int32_t)model->tip;
    model->sale.commission_cents = (int32_t)model->commission;
    if (till(&call->config, model->sale.terminal)) model->sale.flags |= BANK_SALE_TILL;
    viva_fuzz_record_set(&call->records[index], OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE, &model->sale, sizeof model->sale);
}

static bool repeat_member(viva_fuzz_bytes *bytes, viva_fuzz_row *row, uint32_t known) {
    uint8_t pick = viva_fuzz_byte(bytes);
    if (bytes->tame || known == 0 || (pick & 3u) != 3u) return false;
    viva_fuzz_row_add(row, row->members[(pick >> 2) % known].key, &row->members[(pick >> 2) % known].value);
    return true;
}

void viva_fuzz_sale_element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index) {
    static viva_fuzz_row row;
    static sale_model model;
    uint8_t shape = viva_fuzz_byte(bytes);
    uint32_t missing = shape >= 0xC0u ? viva_fuzz_u32(bytes) : 0u;
    bool repeated;
    memset(&model, 0, sizeof model);
    row.count = 0;
    bytes->tame = shape < 0xC0u;
    for (uint32_t field = 0; field < SALE_FIELDS; field++) {
        viva_fuzz_value value = {.len = 0, .overlong = false};
        bool optional = field >= 5u && field <= 8u;
        if ((missing >> (optional ? field : field * 3u % 32u)) & 1u) continue;
        sale_fields[field](bytes, &value, &model);
        viva_fuzz_row_add(&row, sale_keys[field], &value);
    }
    repeated = repeat_member(bytes, &row, row.count);
    for (uint32_t place = 0; place < (shape & 3u); place++) viva_fuzz_row_extra(bytes, &row);
    viva_fuzz_row_shuffle(bytes, &row);
    if ((shape & 4u) != 0) viva_fuzz_row_last(&row, "TransactionType");
    viva_fuzz_doc_row(bytes, &row);
    bytes->tame = false;
    sale_expect(call, index, &model, repeated);
}
