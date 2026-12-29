#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_money/src/view_money_glue.h"
#include "systems/money/money/view_money/src/view_money_sheet_part.h"

typedef struct income_night {
    const view_money_sheet_read *read;
    const money_sales_shared_night *stored;
    const money_sales_shared_night *record;
} income_night;

static int64_t income_of(const money_sales_shared_night *record) {
    return view_money_add(view_money_add(record->bar_cents, record->door_cents), record->other_reg_cents);
}

static const money_sales_shared_night *record_of(const money_sales_shared_sales *sales, int32_t night) {
    const money_sales_shared_night *stored = money_sales_shared_night_of(sales, night);
    return stored != NULL && stored->source != MONEY_SOURCE_NONE ? stored : NULL;
}

static void put_row(rows *builder, const view_money_sheet_read *read) {
    char date[WORDS_DATE_BYTES];
    char day[WORDS_DAY_BYTES];
    rows_begin(builder, VIEW_MONEY_SHEET_ROW_NIGHT);
    rows_text(builder, VIEW_MONEY_SHEET_KEY_ID, (core_str_t){date, words_date_text(read->night, date, sizeof date)});
    rows_text(builder, VIEW_MONEY_SHEET_KEY_DAY, (core_str_t){day, words_day_text(read->night, day, sizeof day)});
}

static const char *settled_words(const income_night *night) {
    if (night->record->source == MONEY_SOURCE_TOTALS) {
        return "Income, VAT included. Only bar and door are known for this night.";
    }
    if (night->record->open > 0) return "Income, VAT included. The night is over, but not every receipt is closed.";
    return "Income, VAT included. All receipts are in.";
}

static const char *settled_short(const income_night *night) {
    return settled_words(night) + sizeof "Income, VAT included. " - 1;
}

static bool still_open(const income_night *night) {
    return !money_sales_shared_night_final(night->read->sales, night->read->night);
}

static void put_running_words(rows *builder, const view_money_sheet_read *read) {
    char day[WORDS_LONG_DAY_BYTES + 1] = {0};
    view_money_sheet_line line;
    if (read->now_utc >= eutime_night_start_utc(read->night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S)) {
        view_money_sheet_put_words(builder, VIEW_MONEY_SHEET_KEY_TEXT,
                                   "Income so far, VAT included. The last receipts have not been fetched yet.");
        return;
    }
    (void)words_long_day_text(read->night + 1, day, WORDS_LONG_DAY_BYTES);
    view_money_sheet_line_open(&line);
    view_money_sheet_line_words(&line, "Income so far, VAT included. More can come in until 12:00 on ");
    view_money_sheet_line_words(&line, day);
    view_money_sheet_line_words(&line, ".");
    rows_text(builder, VIEW_MONEY_SHEET_KEY_TEXT, core_buf_str(&line.out));
}

static void put_total(rows *builder, const income_night *night) {
    rows_begin(builder, VIEW_MONEY_SHEET_ROW_TOTAL);
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_AMOUNT, income_of(night->record));
    if (still_open(night)) {
        put_running_words(builder, night->read);
        return;
    }
    view_money_sheet_put_words(builder, VIEW_MONEY_SHEET_KEY_TEXT, settled_words(night));
}

static void put_parts(rows *builder, const money_sales_shared_night *record) {
    view_money_sheet_put_named(builder, VIEW_MONEY_SHEET_ROW_PART, "Bar", record->bar_cents);
    view_money_sheet_put_named(builder, VIEW_MONEY_SHEET_ROW_PART, "Door", record->door_cents);
    if (record->other_reg_cents == 0) return;
    view_money_sheet_put_named(builder, VIEW_MONEY_SHEET_ROW_PART, "Other tills", record->other_reg_cents);
}

static void put_cash_and_card(view_money_sheet_line *line, const money_sales_shared_night *record, bool open) {
    if (!open || record->cash_cents != 0) {
        view_money_sheet_line_words(line, "Paid in cash ");
        view_money_sheet_line_money(line, record->cash_cents);
        view_money_sheet_line_words(line, ", by card ");
        view_money_sheet_line_money(line, record->card_cents);
        return;
    }
    if (record->card_cents == 0) {
        view_money_sheet_line_words(line, "Nothing paid in cash or by card so far");
        return;
    }
    view_money_sheet_line_words(line, "Nothing paid in cash so far, by card ");
    view_money_sheet_line_money(line, record->card_cents);
}

static bool nothing_paid(const money_sales_shared_night *record) {
    return record->cash_cents == 0 && record->card_cents == 0 && record->other_pay_cents == 0;
}

static void put_payments(view_money_sheet_line *line, const money_sales_shared_night *record, bool open) {
    put_cash_and_card(line, record, open);
    if (record->other_pay_cents != 0) {
        view_money_sheet_line_words(line, ", otherwise ");
        view_money_sheet_line_money(line, record->other_pay_cents);
    }
    view_money_sheet_line_words(line, ", tips at the till included");
}

static void put_paid(rows *builder, const income_night *night) {
    view_money_sheet_line line;
    bool open = still_open(night);
    view_money_sheet_line_open(&line);
    if (open && nothing_paid(night->record)) {
        view_money_sheet_line_words(&line, "Nothing paid so far");
    } else {
        put_payments(&line, night->record, open);
    }
    view_money_sheet_line_put(builder, VIEW_MONEY_SHEET_ROW_PAID, &line);
}

static bool from_receipts(const income_night *night) {
    return night->record != NULL && night->record->source != MONEY_SOURCE_TOTALS;
}

static const char *terminal_words(const view_money_sheet_read *read) {
    return money_bank_night_final(read->bank, read->night) ? "Tips on the card terminal" : "Tips on the card terminal so far";
}

static void put_tips(rows *builder, const income_night *night) {
    const money_bank_night *terminal = money_bank_night_of(night->read->bank, night->read->night);
    if (from_receipts(night)) {
        view_money_sheet_put_named(builder, VIEW_MONEY_SHEET_ROW_TIP, "Tips at the till", night->record->tip_cents);
    }
    if (terminal != NULL) {
        view_money_sheet_put_named(builder, VIEW_MONEY_SHEET_ROW_TIP, terminal_words(night->read), terminal->tip_cents);
    }
}

static void put_paid_so_far(view_money_sheet_line *line, const money_sales_shared_night *stored) {
    if (stored->open_cents == 0) {
        view_money_sheet_line_words(line, stored->open == 1 ? "nothing is paid on it yet" : "nothing is paid on them yet");
        return;
    }
    view_money_sheet_line_money(line, stored->open_cents);
    view_money_sheet_line_words(line, stored->open == 1 ? " paid on it so far" : " paid on them so far");
}

static void put_open_receipts(rows *builder, const money_sales_shared_night *stored) {
    view_money_sheet_line line;
    if (stored == NULL || stored->open == 0) return;
    view_money_sheet_line_open(&line);
    core_buf_put_u64(&line.out, stored->open);
    view_money_sheet_line_words(&line, stored->open == 1 ? " receipt is still open, " : " receipts are still open, ");
    put_paid_so_far(&line, stored);
    view_money_sheet_line_words(&line, stored->open == 1 ? ". It is not in the income." : ". They are not in the income.");
    view_money_sheet_line_put(builder, VIEW_MONEY_SHEET_ROW_NOTE, &line);
}

static void put_refused(rows *builder, const money_sales_shared_night *stored) {
    view_money_sheet_line line;
    if (stored == NULL || stored->refused == 0) return;
    view_money_sheet_line_open(&line);
    core_buf_put_u64(&line.out, stored->refused);
    view_money_sheet_line_words(&line, stored->refused == 1 ? " correction came too late and is not counted."
                                                            : " corrections came too late and are not counted.");
    view_money_sheet_line_words(&line, " The income can be wrong by that.");
    view_money_sheet_line_put(builder, VIEW_MONEY_SHEET_ROW_NOTE, &line);
}

static void put_tip_gaps(rows *builder, const income_night *night, bool terminal_known) {
    if (from_receipts(night) && !terminal_known) {
        view_money_sheet_put_note(builder, "Tips on the card terminal are not known for this night.");
    }
    if (night->record != NULL && night->record->source == MONEY_SOURCE_TOTALS) {
        view_money_sheet_put_note(builder, "Tips at the till are not known for this night.");
    }
}

static void put_settled(rows *builder, const income_night *night) {
    if (!night->read->costs_page || night->record == NULL) return;
    view_money_sheet_put_note(builder, still_open(night) ? "So far: more can come in." : settled_short(night));
}

static bool not_begun(const view_money_sheet_read *read) {
    return read->now_utc < eutime_night_start_utc(read->night, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

static void put_notes(rows *builder, const income_night *night) {
    bool terminal_known = money_bank_night_of(night->read->bank, night->read->night) != NULL;
    bool tips_here = !night->read->costs_page && !night->read->way_to_costs;
    if (tips_here && (from_receipts(night) || terminal_known)) view_money_sheet_put_note(builder, "For the staff, not in the income.");
    put_settled(builder, night);
    if (night->record == NULL) {
        view_money_sheet_put_note(builder, not_begun(night->read) ? "The night has not begun."
                                                                : "No income is known for this night.");
    }
    put_open_receipts(builder, night->stored);
    put_refused(builder, night->stored);
    if (tips_here) put_tip_gaps(builder, night, terminal_known);
}

static void put_way(rows *builder, int32_t night, core_str_t thing, const char *words) {
    char link[sizeof "money_night:" + WORDS_DATE_BYTES];
    size_t length = thing.len;
    memcpy(link, thing.ptr, length);
    length += words_date_text(night, link + length, WORDS_DATE_BYTES);
    rows_begin(builder, VIEW_MONEY_SHEET_ROW_MORE);
    rows_text(builder, VIEW_MONEY_SHEET_KEY_ID, (core_str_t){link + thing.len, length - thing.len});
    rows_text(builder, VIEW_MONEY_SHEET_KEY_OPEN, (core_str_t){link, length});
    view_money_sheet_put_words(builder, VIEW_MONEY_SHEET_KEY_WORDS, words);
}

static void put_more(rows *builder, const income_night *night) {
    const view_money_sheet_read *read = night->read;
    bool apart = read->way_to_costs || read->costs_page;
    if (read->way_to_costs) put_way(builder, read->night, core_str_from_cstr("money_night:"), "Costs and what is left");
    if (!read->lead || !from_receipts(night)) return;
    put_way(builder, read->night, core_str_from_cstr(apart ? "sold_night:" : "money_night:"), "What was sold");
}

static income_night night_of(const view_money_sheet_read *read) {
    return (income_night){.read = read,
                          .stored = money_sales_shared_night_of(read->sales, read->night),
                          .record = record_of(read->sales, read->night)};
}

bool view_money_sheet_is_before(const view_money_sheet_read *read) {
    return read->sales != NULL && record_of(read->sales, read->night) == NULL && not_begun(read);
}

static void put_costs_so_far(rows *builder, const view_money_sheet_read *read) {
    if (read->before != VIEW_MONEY_SHEET_BEFORE_COSTS) return;
    put_row(builder, read);
    put_way(builder, read->night, core_str_from_cstr("money_night:"), "Costs so far");
}

static void put_came_in(rows *builder, const income_night *night) {
    if (night->record == NULL) return;
    if (!night->read->costs_page) put_total(builder, night);
    put_parts(builder, night->record);
    if (!night->read->costs_page) return;
    view_money_sheet_put_named(builder, VIEW_MONEY_SHEET_ROW_PART, "Came in, VAT included", income_of(night->record));
}

static void fill_income(rows *builder, const void *subject) {
    const view_money_sheet_read *read = subject;
    income_night night = night_of(read);
    if (read->before != VIEW_MONEY_SHEET_BEFORE_TOLD && view_money_sheet_is_before(read)) {
        put_costs_so_far(builder, read);
        return;
    }
    put_row(builder, read);
    put_came_in(builder, &night);
    if (from_receipts(&night) && !read->way_to_costs) put_paid(builder, &night);
    if (!read->costs_page && !read->way_to_costs) put_tips(builder, &night);
    put_notes(builder, &night);
    put_more(builder, &night);
}

static void fill_tips(rows *builder, const void *subject) {
    const view_money_sheet_read *read = subject;
    income_night night = night_of(read);
    const money_bank_night *terminal = money_bank_night_of(read->bank, read->night);
    put_row(builder, read);
    if (from_receipts(&night)) view_money_sheet_put_named(builder, VIEW_MONEY_SHEET_ROW_TIP, "At the till", night.record->tip_cents);
    if (terminal != NULL) {
        view_money_sheet_put_named(builder, VIEW_MONEY_SHEET_ROW_TIP,
                                   money_bank_night_final(read->bank, read->night) ? "On the card terminal" : "On the card terminal so far",
                                   terminal->tip_cents);
    }
    if (from_receipts(&night) || terminal != NULL) view_money_sheet_put_note(builder, "Not in the income.");
    put_tip_gaps(builder, &night, terminal != NULL);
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
