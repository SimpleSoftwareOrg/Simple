#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { PAYEE_FIELDS = 6, ID_BYTES = 16 };

typedef struct payee_model {
    viva_fuzz_payee payee;
    bool account_ok, iban_ok, bad;
} payee_model;

typedef void (*payee_field)(viva_fuzz_bytes *bytes, viva_fuzz_value *value, payee_model *model);

static const char *const payee_keys[PAYEE_FIELDS] = {"BankAccountId", "Iban",         "BeneficiaryName",
                                                     "FriendlyName",  "CurrencyCode", "IsArchived"};

static void take_account(viva_fuzz_bytes *bytes, viva_fuzz_value *value, payee_model *model) {
    viva_fuzz_ident ident;
    viva_fuzz_account_value(bytes, value, &ident);
    model->account_ok = ident.ok;
    memcpy(model->payee.put.account, ident.bytes, sizeof model->payee.put.account);
}

static void take_iban(viva_fuzz_bytes *bytes, viva_fuzz_value *value, payee_model *model) {
    viva_fuzz_iban iban;
    viva_fuzz_iban_value(bytes, value, &iban);
    model->iban_ok = iban.ok;
    if (!iban.ok) return;
    memcpy(model->payee.put.iban, iban.clean, sizeof model->payee.put.iban);
    model->payee.put.iban_len = iban.len;
}

static void take_name(viva_fuzz_bytes *bytes, viva_fuzz_value *value, payee_model *model, uint32_t which) {
    viva_fuzz_text text;
    bank_wallet_name *name = &model->payee.names[which];
    bool cut = false;
    viva_fuzz_text_value(bytes, value, &text);
    if (text.null) return;
    if (!text.string) {
        model->bad = true;
        return;
    }
    name->len = (uint8_t)viva_fuzz_clean_text(&text, name->text, sizeof name->text, &cut);
    name->flags = cut ? BANK_NAME_CUT : 0u;
}

static void take_beneficiary(viva_fuzz_bytes *bytes, viva_fuzz_value *value, payee_model *model) {
    take_name(bytes, value, model, 0);
}

static void take_friendly(viva_fuzz_bytes *bytes, viva_fuzz_value *value, payee_model *model) {
    take_name(bytes, value, model, 1);
}

static void take_currency(viva_fuzz_bytes *bytes, viva_fuzz_value *value, payee_model *model) {
    viva_fuzz_number parsed;
    viva_fuzz_number_value(bytes, value, &parsed);
    if (parsed.null) return;
    if (!parsed.ok || parsed.value == 0 || parsed.value > BANK_CURRENCY_MAX) {
        model->bad = true;
        return;
    }
    model->payee.put.currency = (uint16_t)parsed.value;
}

static void take_archived(viva_fuzz_bytes *bytes, viva_fuzz_value *value, payee_model *model) {
    static const char *const flags[8] = {"false", "true", "null", "false", "1", "\"true\"", "[]", "0"};
    uint8_t pick = viva_fuzz_mode(bytes);
    uint8_t choice = pick < VIVA_FUZZ_WILD ? pick % 4u : 4u + pick % 4u;
    viva_fuzz_value_put(value, flags[choice]);
    if (choice == 1u) model->payee.put.flags = BANK_BENEFICIARY_ARCHIVED;
    if (choice >= 4u) model->bad = true;
}

static const payee_field payee_fields[PAYEE_FIELDS] = {take_account,  take_iban,     take_beneficiary,
                                                       take_friendly, take_currency, take_archived};

static bool repeat_member(viva_fuzz_bytes *bytes, viva_fuzz_row *row) {
    uint8_t pick = viva_fuzz_byte(bytes);
    uint32_t known = row->count;
    if (bytes->tame || known == 0 || (pick & 3u) != 3u) return false;
    viva_fuzz_row_add(row, row->members[(pick >> 2) % known].key, &row->members[(pick >> 2) % known].value);
    return true;
}

static void name_heads(viva_fuzz_payee *payee) {
    for (uint32_t which = 0; which < 2u; which++) {
        memcpy(payee->names[which].account, payee->put.account, sizeof payee->names[which].account);
        payee->names[which].field = which == 0 ? (uint8_t)BANK_NAME_BENEFICIARY : (uint8_t)BANK_NAME_FRIENDLY;
    }
}

void viva_fuzz_payee_element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index) {
    static viva_fuzz_row row;
    static payee_model model;
    uint8_t shape = viva_fuzz_byte(bytes);
    uint32_t missing = shape >= 0xC0u ? viva_fuzz_byte(bytes) : 0u;
    bool repeated;
    memset(&model, 0, sizeof model);
    row.count = 0;
    bytes->tame = shape < 0xC0u;
    for (uint32_t field = 0; field < PAYEE_FIELDS; field++) {
        viva_fuzz_value value = {.len = 0, .overlong = false};
        if ((missing >> field) & 1u) continue;
        payee_fields[field](bytes, &value, &model);
        viva_fuzz_row_add(&row, payee_keys[field], &value);
    }
    repeated = repeat_member(bytes, &row);
    for (uint32_t place = 0; place < (shape & 3u); place++) viva_fuzz_row_extra(bytes, &row);
    viva_fuzz_row_shuffle(bytes, &row);
    viva_fuzz_doc_row(bytes, &row);
    bytes->tame = false;
    model.payee.ok = !repeated && !model.bad && model.account_ok && model.iban_ok;
    name_heads(&model.payee);
    call->payees[index] = model.payee;
}

static uint32_t payee_list(const viva_fuzz_call *call, viva_fuzz_payee *list, uint32_t *skipped) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < call->elements; index++) {
        const viva_fuzz_payee *payee = &call->payees[index];
        uint32_t place = 0;
        while (place < count && memcmp(list[place].put.account, payee->put.account, sizeof payee->put.account) < 0) place++;
        if (!payee->ok || (place < count && memcmp(list[place].put.account, payee->put.account, ID_BYTES) == 0) ||
            count >= VIVA_PARSE_PAYEES_MAX) {
            (*skipped)++;
            continue;
        }
        memmove(&list[place + 1u], &list[place], (count - place) * sizeof list[0]);
        list[place] = *payee;
        count++;
    }
    return count;
}

static void put_payee(viva_fuzz_call *call, const viva_fuzz_payee *payee, const uint8_t *prev) {
    bank_wallet_beneficiary put = payee->put;
    memcpy(put.prev_account, prev, sizeof put.prev_account);
    viva_fuzz_expect_add(&call->expect, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY, &put, sizeof put);
    viva_fuzz_expect_add(&call->expect, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY_NAME, &payee->names[0],
                         sizeof payee->names[0]);
    viva_fuzz_expect_add(&call->expect, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY_NAME, &payee->names[1],
                         sizeof payee->names[1]);
}

static void put_end(viva_fuzz_call *call, const uint8_t *prev, viva_done *done) {
    bank_wallet_beneficiary end;
    memset(&end, 0, sizeof end);
    memcpy(end.prev_account, prev, sizeof end.prev_account);
    viva_fuzz_expect_add(&call->expect, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY, &end, sizeof end);
    done->flags |= VIVA_DONE_LIST_COMPLETE;
}

static const uint8_t *previous(const viva_fuzz_payee *list, uint32_t place, bool complete) {
    static const uint8_t none[ID_BYTES];
    if (!complete) return list[place].put.account;
    return place == 0 ? none : list[place - 1u].put.account;
}

void viva_fuzz_expect_payees(viva_fuzz_call *call, viva_done *done) {
    static viva_fuzz_payee list[VIVA_PARSE_PAYEES_MAX + 1];
    uint32_t skipped = 0, count = payee_list(call, list, &skipped);
    bool complete = skipped == 0;
    done->rows = call->elements;
    done->skipped = skipped;
    if (!call->blob && count > VIVA_PARSE_PAYEES_SLICE) {
        done->answer = VIVA_ANSWER_MALFORMED;
        viva_fuzz_expect_result(call, OUTCALL_OUTCOME_BAD_ANSWER, done, true);
        return;
    }
    for (uint32_t first = 0;; first += VIVA_PARSE_PAYEES_SLICE) {
        uint32_t last = count - first > VIVA_PARSE_PAYEES_SLICE ? first + VIVA_PARSE_PAYEES_SLICE : count;
        for (uint32_t place = first; place < last; place++) put_payee(call, &list[place], previous(list, place, complete));
        done->put += (last - first) * 3u;
        if (last < count) {
            viva_fuzz_expect_next(call, call->first_offset, last, done);
            continue;
        }
        if (complete) put_end(call, previous(list, last, true), done);
        done->answer = VIVA_ANSWER_DATA;
        viva_fuzz_expect_result(call, OUTCALL_OUTCOME_OK, done, first == 0);
        return;
    }
}
