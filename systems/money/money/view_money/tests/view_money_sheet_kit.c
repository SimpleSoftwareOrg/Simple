#include "systems/money/money/view_money/tests/view_money_sheet_kit.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"

enum { KIT_WORDS_BYTES = 256 };

static money_sales_shared_sales sales_state;
static money_bank_bank bank_state;
static unsigned char reply_bytes[ROWS_TAIL_MAX];
static char json_text[SHEET_KIT_JSON_BYTES];

void sheet_kit_reset(void) {
    memset(&sales_state, 0, sizeof sales_state);
    memset(&bank_state, 0, sizeof bank_state);
}

money_sales_shared_sales *sheet_kit_sales(void) {
    return &sales_state;
}

money_bank_bank *sheet_kit_bank(void) {
    return &bank_state;
}

money_sales_shared_night *sheet_kit_night(int32_t night, uint8_t source, const sheet_kit_money *money) {
    money_sales_shared_night *record = &sales_state.nights[sales_state.n_nights];
    sales_state.n_nights++;
    *record = (money_sales_shared_night){.night = night, .source = source, .bar_cents = money->bar,
                                         .door_cents = money->door, .other_reg_cents = money->other_register,
                                         .cash_cents = money->cash, .card_cents = money->card,
                                         .other_pay_cents = money->other_pay, .tip_cents = money->tip};
    return record;
}

void sheet_kit_taken_up_to(int32_t night) {
    sales_state.taken_up_to_utc = eutime_night_start_utc(night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

void sheet_kit_terminal(int32_t night, int64_t tip_cents) {
    bank_state.night[bank_state.n_nights] = (money_bank_night){.night = night, .tip_cents = tip_cents};
    bank_state.n_nights++;
    bank_state.taken_up_to_utc = eutime_night_start_utc(night + 1, MONEY_BANK_UTC_OFFSET_S);
}

view_money_sheet_read sheet_kit_asked(int32_t night) {
    return (view_money_sheet_read){.sales = &sales_state, .bank = &bank_state,
                                   .now_utc = eutime_night_start_utc(night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S), .night = night};
}

static core_str_t shown_as_is(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *written(const rows_table *table, uint32_t bytes) {
    static char place[KIT_WORDS_BYTES];
    rows_data data;
    rows_place row = {0};
    rows_place loose = {0};
    core_buf_t out;
    json_writer_t writer;
    static face_words told = {.base_offset_s = MONEY_SALES_SHARED_UTC_OFFSET_S};
    const rows_words words = {.place = place, .capacity = sizeof place, .shown = shown_as_is, .context = &told,
                              .told = face_words_told, .plain = face_words_plain, .broken = core_str_from_cstr("BROKEN")};
    if (!rows_data_open(&data, reply_bytes, bytes, table) || rows_data_unnamed(&data, &loose)) return "unnamed";
    if (rows_data_idless(&data, &loose) || !rows_data_next(&data, &row)) return "no row";
    if (!core_buf_init(&out, json_text, sizeof json_text - 1) || !json_w_init(&writer, &out)) return "no room";
    if (!rows_data_write(&data, row, &words, &writer) || !json_w_done(&writer)) return "not written";
    json_text[core_buf_str(&out).len] = '\0';
    return rows_data_next(&data, &row) ? "two rows" : json_text;
}

const char *sheet_kit_tips(const view_money_sheet_read *read) {
    uint32_t bytes = 0;
    if (!view_money_sheet_tips_collect(read, reply_bytes, sizeof reply_bytes, &bytes)) return "refused";
    return written(&view_money_sheet_tips_table, bytes);
}

const char *sheet_kit_written(const view_money_sheet_read *read) {
    uint32_t bytes = 0;
    if (!view_money_sheet_night_collect(read, reply_bytes, sizeof reply_bytes, &bytes)) return "refused";
    return written(&view_money_sheet_night_table, bytes);
}

bool sheet_kit_says(const char *json, const char *words) {
    return strstr(json, words) != NULL;
}
