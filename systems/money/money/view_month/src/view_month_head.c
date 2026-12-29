#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/money/view_month/src/view_month_part.h"

enum { VIEW_MONTHS = 12, VIEW_MONTH_YEAR_SIGNS = 4, VIEW_MONTH_TENS_AT = 5, VIEW_MONTH_ONES_AT = 6 };

static const char *const view_month_month_names[VIEW_MONTHS] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"};

const char *view_month_month_name(int32_t first) {
    static const char *const codes[VIEW_MONTHS] = {"01", "02", "03", "04", "05", "06",
                                                  "07", "08", "09", "10", "11", "12"};
    char month[WORDS_MONTH_BYTES];
    size_t number = 0;
    if (words_month_text(first, month, sizeof month) != WORDS_MONTH_BYTES) return "";
    while (number < VIEW_MONTHS) {
        if (month[VIEW_MONTH_TENS_AT] == codes[number][0] && month[VIEW_MONTH_ONES_AT] == codes[number][1]) return view_month_month_names[number];
        number++;
    }
    return "";
}

size_t view_month_sheet_words(int32_t first, char *place, size_t capacity) {
    char date[WORDS_DATE_BYTES];
    core_buf_t out;
    if (words_date_text(first, date, sizeof date) != WORDS_DATE_BYTES || !core_buf_init(&out, place, capacity)) return 0;
    core_buf_put_str(&out, core_str_from_cstr(view_month_month_name(first)));
    core_buf_put_str(&out, core_str_from_cstr(" "));
    core_buf_put(&out, date, VIEW_MONTH_YEAR_SIGNS);
    return core_buf_overflow(&out) ? 0 : core_buf_len(&out);
}

void view_month_fill_month(rows *builder, int32_t first) {
    char month[WORDS_MONTH_BYTES];
    char title[VIEW_MONTH_WORDS_BYTES];
    rows_text(builder, VIEW_MONTH_KEY_ID, (core_str_t){month, words_month_text(first, month, sizeof month)});
    rows_text(builder, VIEW_MONTH_KEY_MONTH_WORDS, (core_str_t){title, view_month_sheet_words(first, title, sizeof title)});
}

bool view_month_missing(const costs_month *month) {
    return month->has_lines && (view_month_unknown_month_rows(month) > 0 || month->n_incomplete > 0 || !costs_month_goods_whole(&month->goods));
}

static bool view_month_cost_entered(const costs_month *month) {
    for (uint32_t index = 0; index < view_month_rows(month); index++) {
        if (month->row[index].known) return true;
    }
    for (uint32_t index = 0; index < view_month_belows(month); index++) {
        if (month->below[index].known) return true;
    }
    return month->ahead_cents != 0 || month->ahead_below_cents != 0;
}

bool view_month_empty(const costs_month *month) {
    if (!month->begun || (month->gaps & (COSTS_MONTH_GAP_LIMIT | COSTS_MONTH_GAP_OVERFLOW)) != 0) return false;
    if (view_month_nights(month) > 0 || month->n_with_income > 0 || month->n_incomplete > 0) return false;
    if (month->gross_cents != 0 || month->tip_cents != 0) return false;
    return !month->has_lines || !view_month_cost_entered(month);
}

bool view_month_so_far(const costs_month *month) {
    return month->open || month->n_not_final > 0;
}

static void view_month_put_result_row(rows *builder, const view_month_sheet_read *read) {
    const costs_month *month = read->month;
    view_month_line line;
    view_month_open(&line);
    if (month->estimated && !view_month_missing(month)) view_month_say(&line, "about ");
    view_month_money(&line, month->left_cents);
    view_month_put(builder, VIEW_MONTH_KEY_AMOUNT, &line);
}

static void view_month_put_result_text(rows *builder, const view_month_sheet_read *read, const char *name) {
    const costs_month *month = read->month;
    view_month_line line;
    view_month_open(&line);
    view_month_say(&line, month->left_cents < 0 ? "is the loss of " : "stays from ");
    view_month_say(&line, name);
    view_month_say(&line, view_month_so_far(month) ? " so far." : ".");
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_wait(rows *builder, const char *name, bool begun) {
    view_month_line line;
    view_month_open(&line);
    if (!begun) {
        view_month_say(&line, name);
        view_month_say(&line, " has not begun.");
    } else {
        view_month_say(&line, "What stays from ");
        view_month_say(&line, name);
        view_month_say(&line, " is not known yet.");
    }
    rows_begin(builder, VIEW_MONTH_SHAPE_WAIT);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static bool view_month_income_missing(const costs_month *month) {
    for (uint32_t index = 0; index < view_month_nights(month); index++) {
        const costs_month_night *night = &month->night[index];
        if (night->took_place && night->income_state != COSTS_NIGHT_SALES_KNOWN) return true;
    }
    return false;
}

static bool view_month_good(const costs_month *month) {
    return month->left_cents > 0 && month->n_not_final == 0 && !view_month_missing(month);
}

static void view_month_put_doubt(rows *builder, const costs_month *month) {
    bool income_missing = view_month_income_missing(month);
    const char *words = "known so far, it can become less";
    if (!view_month_missing(month) && month->n_not_final == 0 && !income_missing) return;
    if (view_month_so_far(month) || income_missing) words = "known so far, it can still change";
    view_month_put_row_words(builder, VIEW_MONTH_SHAPE_WAIT, words);
}

void view_month_fill_leading(rows *builder, const view_month_sheet_read *read) {
    const costs_month *month = read->month;
    const char *name = view_month_month_name(read->first);
    if (view_month_empty(month)) return;
    if (month->left_known) {
        rows_begin(builder, view_month_good(month) ? VIEW_MONTH_SHAPE_GOOD : VIEW_MONTH_SHAPE_LEAD);
        view_month_put_result_row(builder, read);
        view_month_put_result_text(builder, read, name);
    }
    if (!month->begun) {
        view_month_put_wait(builder, name, false);
        return;
    }
    if (month->left_known) view_month_put_doubt(builder, month);
    if (month->has_lines && !month->left_known) view_month_put_wait(builder, name, true);
}

void view_month_fill_last(rows *builder, const view_month_sheet_read *read) {
    const costs_month *month = read->month;
    const char *name = "Stays";
    if (!month->left_known || view_month_empty(month)) return;
    if (view_month_so_far(month)) name = month->estimated ? "Stays so far, about" : "Stays so far";
    else name = month->estimated ? "Stays, about" : "Stays";
    if (view_month_missing(month)) name = "Stays, known so far";
    rows_begin(builder, VIEW_MONTH_SHAPE_LAST);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, name);
    view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", month->left_cents);
}
