#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_money/src/view_money_sheet_part.h"

enum { SHEET_LINK_BYTES = sizeof "money_night:" + WORDS_DATE_BYTES };

static const money_sales_shared_night *record_of(const view_money_sheet_read *read) {
    const money_sales_shared_night *stored = money_sales_shared_night_of(read->sales, read->night);
    return stored != NULL && stored->source != MONEY_SOURCE_NONE ? stored : NULL;
}

static bool from_receipts(const money_sales_shared_night *record) {
    return record != NULL && record->source != MONEY_SOURCE_TOTALS;
}

static bool begun(const view_money_sheet_read *read, int32_t night) {
    return read->now_utc >= eutime_night_start_utc(night, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

bool view_money_sheet_is_before(const view_money_sheet_read *read) {
    return read->sales != NULL && record_of(read) == NULL && !begun(read, read->night);
}

static void put_night(rows *builder, const view_money_sheet_read *read) {
    char date[WORDS_DATE_BYTES];
    rows_begin(builder, VIEW_MONEY_SHEET_ROW_NIGHT);
    rows_text(builder, VIEW_MONEY_SHEET_KEY_ID, (core_str_t){date, words_date_text(read->night, date, sizeof date)});
    rows_signed(builder, VIEW_MONEY_SHEET_KEY_DAY, read->night);
}

static void put_source(rows *builder, const money_sales_shared_night *record) {
    if (record == NULL) return;
    rows_text(builder, VIEW_MONEY_SHEET_KEY_SOURCE, core_str_from_cstr(from_receipts(record) ? "receipts" : "totals"));
}

static void put_clock(rows *builder, const view_money_sheet_read *read) {
    rows_unsigned(builder, VIEW_MONEY_SHEET_KEY_FINAL, money_sales_shared_night_final(read->sales, read->night));
    rows_unsigned(builder, VIEW_MONEY_SHEET_KEY_BEGUN, begun(read, read->night));
    rows_unsigned(builder, VIEW_MONEY_SHEET_KEY_OVER, begun(read, read->night + 1));
    rows_signed(builder, VIEW_MONEY_SHEET_KEY_END_DAY, read->night + 1);
}

static void put_income(rows *builder, const money_sales_shared_night *record) {
    if (record == NULL) return;
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_BAR, record->bar_cents);
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_DOOR, record->door_cents);
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_OTHER, record->other_reg_cents);
    if (!from_receipts(record)) return;
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_CASH, record->cash_cents);
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_CARD, record->card_cents);
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_OTHER_PAID, record->other_pay_cents);
}

static void put_tips(rows *builder, const view_money_sheet_read *read) {
    const money_sales_shared_night *record = record_of(read);
    const money_bank_night *terminal = money_bank_night_of(read->bank, read->night);
    if (from_receipts(record)) rows_cents(builder, VIEW_MONEY_SHEET_KEY_TILL_TIP, record->tip_cents);
    if (terminal != NULL) rows_cents(builder, VIEW_MONEY_SHEET_KEY_TERMINAL_TIP, terminal->tip_cents);
    rows_unsigned(builder, VIEW_MONEY_SHEET_KEY_TERMINAL_FINAL, money_bank_night_final(read->bank, read->night));
}

static void put_receipts(rows *builder, const money_sales_shared_night *stored) {
    if (stored == NULL) return;
    rows_unsigned(builder, VIEW_MONEY_SHEET_KEY_OPEN_COUNT, stored->open);
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_OPEN_PAID, stored->open_cents);
    rows_unsigned(builder, VIEW_MONEY_SHEET_KEY_REFUSED_COUNT, stored->refused);
}

static void put_way(rows *builder, uint8_t key, const char *page, int32_t night) {
    char place[SHEET_LINK_BYTES];
    char date[WORDS_DATE_BYTES];
    core_buf_t link;
    if (!core_buf_init(&link, place, sizeof place)) return;
    core_buf_put_str(&link, core_str_from_cstr(page));
    core_buf_put_str(&link, (core_str_t){date, words_date_text(night, date, sizeof date)});
    rows_text(builder, key, core_buf_str(&link));
}

static void put_ways(rows *builder, const view_money_sheet_read *read) {
    bool apart = read->to_costs || read->costs_here;
    rows_unsigned(builder, VIEW_MONEY_SHEET_KEY_COSTS_HERE, read->costs_here);
    if (read->to_costs) put_way(builder, VIEW_MONEY_SHEET_KEY_TO_COSTS, "money_night:", read->night);
    if (!read->to_sold || !from_receipts(record_of(read))) return;
    put_way(builder, VIEW_MONEY_SHEET_KEY_TO_SOLD, apart ? "sold_night:" : "money_night:", read->night);
}

static void fill_income(rows *builder, const void *subject) {
    const view_money_sheet_read *read = subject;
    const money_sales_shared_night *record = record_of(read);
    if (read->left_out) return;
    put_night(builder, read);
    put_source(builder, record);
    put_clock(builder, read);
    put_income(builder, record);
    put_tips(builder, read);
    put_receipts(builder, money_sales_shared_night_of(read->sales, read->night));
    put_ways(builder, read);
}

static void fill_tips(rows *builder, const void *subject) {
    const view_money_sheet_read *read = subject;
    put_night(builder, read);
    put_source(builder, record_of(read));
    rows_unsigned(builder, VIEW_MONEY_SHEET_KEY_FINAL, money_sales_shared_night_final(read->sales, read->night));
    put_tips(builder, read);
}

static bool sheet_reads(const view_money_sheet_read *read) {
    return read != NULL && read->sales != NULL && read->bank != NULL && read->night >= VIEW_MONEY_SHEET_NIGHT_MIN &&
           read->night <= VIEW_MONEY_SHEET_NIGHT_MAX;
}

static bool sheet_collect(const rows_reply *reply, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!sheet_reads(reply->subject)) return false;
    return rows_collect(reply, place, capacity, bytes);
}

bool view_money_sheet_night_collect(const view_money_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = fill_income, .subject = read};
    return sheet_collect(&reply, place, capacity, bytes);
}

bool view_money_sheet_tips_collect(const view_money_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = fill_tips, .subject = read};
    return sheet_collect(&reply, place, capacity, bytes);
}
