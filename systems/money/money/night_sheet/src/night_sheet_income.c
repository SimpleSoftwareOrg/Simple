#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/night_sheet/src/night_sheet_part.h"

typedef struct income_night {
    const night_sheet_read *read;
    const money_sales_shared_night *stored;
    const money_sales_shared_night *record;
} income_night;

static const char *total_words(const income_night *night) {
    if (night->record->source == MONEY_SOURCE_TOTALS) {
        return "Income, VAT included. Only bar and door are known for this night.";
    }
    if (money_sales_shared_night_final(night->read->sales, night->read->night)) {
        return "Income, VAT included. All receipts are in.";
    }
    return "Income so far, VAT included. Not all receipts are in yet.";
}

static void put_total(rows *builder, const income_night *night) {
    rows_begin(builder, NIGHT_SHEET_ROW_TOTAL);
    rows_cents(builder, NIGHT_SHEET_KEY_AMOUNT, night_sheet_income_of(night->record));
    night_sheet_put_words(builder, NIGHT_SHEET_KEY_TEXT, total_words(night));
}

static void put_parts(rows *builder, const money_sales_shared_night *record) {
    night_sheet_put_named(builder, NIGHT_SHEET_ROW_PART, "Bar", record->bar_cents);
    night_sheet_put_named(builder, NIGHT_SHEET_ROW_PART, "Door", record->door_cents);
    if (record->other_reg_cents == 0) return;
    night_sheet_put_named(builder, NIGHT_SHEET_ROW_PART, "Other tills", record->other_reg_cents);
}

static void put_paid(rows *builder, const money_sales_shared_night *record) {
    night_sheet_line line;
    night_sheet_line_open(&line);
    night_sheet_line_words(&line, "Paid in cash ");
    night_sheet_line_money(&line, record->cash_cents);
    night_sheet_line_words(&line, ", by card ");
    night_sheet_line_money(&line, record->card_cents);
    if (record->other_pay_cents != 0) {
        night_sheet_line_words(&line, ", otherwise ");
        night_sheet_line_money(&line, record->other_pay_cents);
    }
    night_sheet_line_words(&line, ", tips included");
    rows_begin(builder, NIGHT_SHEET_ROW_PAID);
    night_sheet_line_put(builder, NIGHT_SHEET_KEY_TEXT, &line);
}

static bool from_receipts(const income_night *night) {
    return night->record != NULL && night->record->source != MONEY_SOURCE_TOTALS;
}

static void put_tips(rows *builder, const income_night *night) {
    const money_bank_night *terminal = money_bank_night_of(night->read->bank, night->read->night);
    if (from_receipts(night)) {
        night_sheet_put_named(builder, NIGHT_SHEET_ROW_TIP, "Tips at the till", night->record->tip_cents);
    }
    if (terminal != NULL && terminal->tip_cents > 0) {
        night_sheet_put_named(builder, NIGHT_SHEET_ROW_TIP, "Tips on the card terminal", terminal->tip_cents);
    }
}

static void put_open_receipts(rows *builder, const money_sales_shared_night *stored) {
    night_sheet_line line;
    if (stored == NULL || stored->open == 0) return;
    night_sheet_line_open(&line);
    night_sheet_line_count(&line, stored->open);
    night_sheet_line_words(&line, stored->open == 1 ? " receipt is still open, " : " receipts are still open, ");
    night_sheet_line_money(&line, stored->open_cents);
    night_sheet_line_words(&line, ".");
    rows_begin(builder, NIGHT_SHEET_ROW_NOTE);
    night_sheet_line_put(builder, NIGHT_SHEET_KEY_TEXT, &line);
}

static void put_notes(rows *builder, const income_night *night) {
    int64_t start = eutime_night_start_utc(night->read->night, MONEY_VENUE_UTC_OFFSET_S);
    if (night->record == NULL) {
        night_sheet_put_note(builder, night->read->now_utc < start ? "The night has not begun."
                                                                   : "No income is known for this night.");
    }
    put_open_receipts(builder, night->stored);
    if (night->record != NULL && night->record->source == MONEY_SOURCE_TOTALS) {
        night_sheet_put_note(builder, "Tips are not known for this night.");
    }
}

static void fill_income(rows *builder, const void *subject) {
    const night_sheet_read *read = subject;
    income_night night = {.read = read,
                          .stored = money_sales_shared_night_of(read->sales, read->night),
                          .record = night_sheet_record(read->sales, read->night)};
    night_sheet_put_row(builder, read);
    if (night.record != NULL) {
        put_total(builder, &night);
        put_parts(builder, night.record);
    }
    if (from_receipts(&night)) put_paid(builder, night.record);
    put_tips(builder, &night);
    put_notes(builder, &night);
}

bool night_sheet_income_collect(const night_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = fill_income, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (read == NULL || read->sales == NULL || read->bank == NULL || !night_sheet_night_known(read->night)) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
