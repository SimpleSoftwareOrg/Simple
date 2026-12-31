#include "systems/money/bank/view_card/tests/view_card_sheet_kit.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"

enum {
    CARD_SHEET_WORDS_BYTES = 256,
    CARD_SHEET_EVENING_S = 21600,
    CARD_SHEET_SALE_TYPE = 5,
    CARD_SHEET_MISSING_SHAPE = 2,
    CARD_SHEET_EXTRA_SHAPE = 3,
    BYTE_MASK = 255,
    SHIFT_ONE = 8,
    SHIFT_TWO = 16
};

static money_bank_state bank_state;
static money_sales_shared_state sales_state;
static view_card_sheet_work sheet_work;
static unsigned char reply_bytes[ROWS_TAIL_MAX];
static char json_text[CARD_SHEET_KIT_JSON_BYTES];

void card_sheet_kit_reset(void) {
    memset(&bank_state, 0, sizeof bank_state);
    memset(&sales_state, 0, sizeof sales_state);
    memset(&sheet_work, 0, sizeof sheet_work);
}

money_bank_bank *card_sheet_kit_bank(void) {
    return &bank_state.bank;
}

money_sales_shared_sales *card_sheet_kit_sales(void) {
    return &sales_state.sales;
}

view_card_sheet_work *card_sheet_kit_work(void) {
    return &sheet_work;
}

int64_t card_sheet_kit_evening(int32_t night) {
    return eutime_night_start_utc(night, MONEY_BANK_UTC_OFFSET_S) + CARD_SHEET_EVENING_S;
}

static const ev_fold *fold_of(const ev_module *module, uint16_t kind) {
    const ev_selector *selector = &module->selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

void card_sheet_kit_sale(uint32_t number, int64_t offset_s, int32_t amount_cents) {
    bank_cardpay_sale sale = {0};
    unsigned char raw[sizeof sale];
    ev_head head = {.len = sizeof sale, .kind = BANK_CARDPAY_SALE_SET, .seq = 1};
    const ev_fold *fold = fold_of(&money_bank_module, BANK_CARDPAY_SALE_SET);
    sale.sale_id[0] = (uint8_t)(number & BYTE_MASK);
    sale.sale_id[1] = (uint8_t)((number >> SHIFT_ONE) & BYTE_MASK);
    sale.sale_id[2] = (uint8_t)((number >> SHIFT_TWO) & BYTE_MASK);
    sale.sale_id[3] = 1u;
    sale.ins_utc = card_sheet_kit_evening(CARD_SHEET_KIT_NIGHT) + offset_s;
    sale.night = CARD_SHEET_KIT_NIGHT;
    sale.amount_cents = amount_cents;
    sale.status = BANK_SALE_FINISHED;
    sale.type = CARD_SHEET_SALE_TYPE;
    sale.flags = BANK_SALE_TILL;
    memcpy(raw, &sale, sizeof sale);
    if (fold != NULL) fold->fold(&bank_state, &head, raw);
}

void card_sheet_kit_receipt(uint32_t number, int64_t offset_s, int32_t card_cents) {
    money_sales_receipt receipt = {0};
    unsigned char raw[sizeof receipt];
    ev_head head = {.len = sizeof receipt, .kind = MONEY_SALES_RECEIPT_SET, .seq = 1};
    const ev_fold *fold = fold_of(&money_sales_shared_module, MONEY_SALES_RECEIPT_SET);
    receipt.receipt = number;
    receipt.night = CARD_SHEET_KIT_NIGHT;
    receipt.complete_utc = card_sheet_kit_evening(CARD_SHEET_KIT_NIGHT) + offset_s;
    receipt.card_cents = card_cents;
    receipt.reg = MONEY_REG_BAR;
    receipt.status = MONEY_RECEIPT_COMPLETE;
    receipt.kind = MONEY_RECEIPT_SALE;
    memcpy(raw, &receipt, sizeof receipt);
    if (fold != NULL) fold->fold(&sales_state, &head, raw);
}

void card_sheet_kit_final(int32_t night) {
    int64_t end_utc = eutime_night_start_utc(night + 1, MONEY_BANK_UTC_OFFSET_S);
    bank_state.bank.taken_up_to_utc = end_utc;
    sales_state.sales.taken_up_to_utc = end_utc;
}

view_card_sheet_read card_sheet_kit_asked(int32_t night) {
    return (view_card_sheet_read){.bank = &bank_state.bank, .sales = &sales_state.sales, .work = &sheet_work,
                                  .night = night};
}

static core_str_t shown_as_is(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *written(uint32_t bytes) {
    static char place[CARD_SHEET_WORDS_BYTES];
    rows_data data;
    rows_place row = {0};
    rows_place loose = {0};
    core_buf_t out;
    json_writer_t writer;
    static face_words told = {.base_offset_s = MONEY_BANK_UTC_OFFSET_S};
    const rows_words words = {.place = place, .capacity = sizeof place, .shown = shown_as_is, .context = &told,
                              .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    if (!rows_data_open(&data, reply_bytes, bytes, &view_card_sheet_night_table) || rows_data_unnamed(&data, &loose)) {
        return "unnamed";
    }
    if (rows_data_idless(&data, &loose) || !rows_data_next(&data, &row)) return "no row";
    if (!core_buf_init(&out, json_text, sizeof json_text - 1) || !json_w_init(&writer, &out)) return "no room";
    if (!rows_data_write(&data, row, &words, &writer) || !json_w_done(&writer)) return "not written";
    json_text[core_buf_str(&out).len] = '\0';
    return rows_data_next(&data, &row) ? "two rows" : json_text;
}

const char *card_sheet_kit_written(const view_card_sheet_read *read) {
    uint32_t bytes = 0;
    if (!view_card_sheet_night_collect(read, reply_bytes, sizeof reply_bytes, &bytes)) return "refused";
    return written(bytes);
}

bool card_sheet_kit_rest(const view_card_sheet_read *read, uint64_t *missing_rest, uint64_t *extra_rest) {
    uint32_t bytes = 0;
    rows_data data;
    rows_place row = {0};
    if (!view_card_sheet_night_collect(read, reply_bytes, sizeof reply_bytes, &bytes)) return false;
    if (!rows_data_open(&data, reply_bytes, bytes, &view_card_sheet_night_table) || !rows_data_next(&data, &row)) {
        return false;
    }
    *missing_rest = rows_data_rest(&data, row, CARD_SHEET_MISSING_SHAPE);
    *extra_rest = rows_data_rest(&data, row, CARD_SHEET_EXTRA_SHAPE);
    return true;
}

bool card_sheet_kit_says(const char *json, const char *words) {
    return strstr(json, words) != NULL;
}
