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
    CARD_SHEET_EXTRA_SHAPE = 3
};

static money_bank_state bank_state;
static money_sales_shared_state sales_state;
static view_card_sheet_work sheet_work;
static unsigned char reply_bytes[ROWS_TAIL_MAX];
static char json_text[CARD_SHEET_KIT_JSON_BYTES];
static int32_t kit_night = CARD_SHEET_KIT_NIGHT;

void card_sheet_kit_reset(void) {
    memset(&bank_state, 0, sizeof bank_state);
    memset(&sales_state, 0, sizeof sales_state);
    memset(&sheet_work, 0, sizeof sheet_work);
    kit_night = CARD_SHEET_KIT_NIGHT;
}

void card_sheet_kit_set_night(int32_t night) {
    kit_night = night;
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

static void add_cents(int64_t *total, int64_t delta) {
    if (delta > 0 && *total > INT64_MAX - delta) *total = INT64_MAX;
    else if (delta < 0 && *total < INT64_MIN - delta) *total = INT64_MIN;
    else *total += delta;
}

static void step_count(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static money_bank_night *bank_night_for(int32_t night) {
    uint32_t used = bank_state.bank.n_nights;
    uint32_t position = 0;
    while (position < used && bank_state.bank.night[position].night < night) position++;
    if (position < used && bank_state.bank.night[position].night == night) return &bank_state.bank.night[position];
    if (used >= MONEY_BANK_NIGHTS_CAP) return NULL;
    memmove(&bank_state.bank.night[position + 1u], &bank_state.bank.night[position],
            (size_t)(used - position) * sizeof bank_state.bank.night[0]);
    bank_state.bank.night[position] = (money_bank_night){.night = night};
    bank_state.bank.n_nights = used + 1u;
    return &bank_state.bank.night[position];
}

static money_sales_shared_night *sales_night_for(int32_t night) {
    uint32_t used = sales_state.sales.n_nights;
    uint32_t position = 0;
    while (position < used && sales_state.sales.nights[position].night < night) position++;
    if (position < used && sales_state.sales.nights[position].night == night) return &sales_state.sales.nights[position];
    if (used >= MONEY_SALES_SHARED_NIGHTS_CAP) return NULL;
    memmove(&sales_state.sales.nights[position + 1u], &sales_state.sales.nights[position],
            (size_t)(used - position) * sizeof sales_state.sales.nights[0]);
    sales_state.sales.nights[position] = (money_sales_shared_night){.night = night};
    sales_state.sales.n_nights = used + 1u;
    return &sales_state.sales.nights[position];
}

void card_sheet_kit_sale(uint32_t number, int64_t offset_s, int32_t amount_cents) {
    money_bank_night *night = bank_night_for(kit_night);
    uint32_t slot = bank_state.bank.kept_next % MONEY_BANK_KEPT_CAP;
    bank_cardpay_sale sale = {0};
    if (night == NULL) return;
    memcpy(sale.sale_id, &number, sizeof number);
    sale.sale_id[sizeof number] = 1u;
    sale.ins_utc = card_sheet_kit_evening(kit_night) + offset_s;
    sale.night = kit_night;
    sale.amount_cents = amount_cents;
    sale.status = BANK_SALE_FINISHED;
    sale.type = CARD_SHEET_SALE_TYPE;
    sale.flags = BANK_SALE_TILL;
    bank_state.bank.kept[slot] = sale;
    bank_state.bank.kept_next = (slot + 1u) % MONEY_BANK_KEPT_CAP;
    if (bank_state.bank.n_kept < MONEY_BANK_KEPT_CAP) bank_state.bank.n_kept++;
    step_count(&night->sales);
    add_cents(&night->amount_cents, amount_cents);
}

void card_sheet_kit_receipt(uint32_t number, int64_t offset_s, int32_t card_cents) {
    money_sales_shared_night *night = sales_night_for(kit_night);
    uint32_t slot = sales_state.sales.kept_next % MONEY_SALES_SHARED_KEPT_CAP;
    money_sales_shared_kept receipt = {0};
    if (number == 0 || night == NULL) return;
    receipt.receipt = number;
    receipt.night = kit_night;
    receipt.complete_utc = card_sheet_kit_evening(kit_night) + offset_s;
    receipt.card_cents = card_cents;
    receipt.reg = MONEY_REG_BAR;
    receipt.status = MONEY_RECEIPT_COMPLETE;
    receipt.kind = MONEY_RECEIPT_SALE;
    sales_state.sales.kept[slot] = receipt;
    sales_state.sales.kept_next = (slot + 1u) % MONEY_SALES_SHARED_KEPT_CAP;
    if (sales_state.sales.n_kept < MONEY_SALES_SHARED_KEPT_CAP) sales_state.sales.n_kept++;
    night->source = MONEY_SOURCE_RECEIPTS;
    step_count(&night->receipts);
    add_cents(&night->card_cents, card_cents);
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
