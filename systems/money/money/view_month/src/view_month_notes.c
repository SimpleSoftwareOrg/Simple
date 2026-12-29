#include <stdint.h>

#include "systems/money/money/view_month/src/view_month_part.h"

static void view_month_say_incomplete_reason(view_month_line *line, const costs_month_night *night) {
    if (night->missing > 0) {
        view_month_count(line, night->missing, "cost is missing.", "costs are missing.");
        return;
    }
    if ((night->reasons & COSTS_NIGHT_LEFT_NO_SALES) != 0) {
        view_month_say(line, "no income is known.");
        return;
    }
    if ((night->reasons & COSTS_NIGHT_LEFT_NO_VAT) != 0) {
        view_month_say(line, "the VAT is not entered.");
        return;
    }
    view_month_say(line, "not all can be counted.");
}

static void view_month_put_incomplete_note(rows *builder, const costs_month_night *night) {
    view_month_line line;
    view_month_open(&line);
    view_month_say_long_day(&line, night->day);
    view_month_say(&line, " is not complete: ");
    view_month_say_incomplete_reason(&line, night);
    rows_begin(builder, VIEW_MONTH_SHAPE_SHORT);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static bool view_month_night_newer(const costs_month *month, uint32_t left, uint32_t right) {
    return month->night[left].day > month->night[right].day;
}

static void view_month_keep_newest(const costs_month *month, uint32_t index, uint32_t selected[VIEW_MONTH_NEWEST_NOTES],
                                   uint32_t *selected_count) {
    uint32_t place = *selected_count;
    if (place < VIEW_MONTH_NEWEST_NOTES) {
        (*selected_count)++;
    } else {
        if (!view_month_night_newer(month, index, selected[VIEW_MONTH_NEWEST_NOTES - 1])) return;
        place = VIEW_MONTH_NEWEST_NOTES - 1;
    }
    while (place > 0 && view_month_night_newer(month, index, selected[place - 1])) {
        selected[place] = selected[place - 1];
        place--;
    }
    selected[place] = index;
}

static void view_month_collect_newest(const costs_month *month, uint32_t selected[VIEW_MONTH_NEWEST_NOTES],
                                      uint32_t *selected_count, uint32_t *total) {
    uint32_t count = view_month_nights(month);
    uint32_t index = 0;
    *selected_count = 0;
    *total = 0;
    while (index < count) {
        if (!month->night[index].left_known) {
            (*total)++;
            view_month_keep_newest(month, index, selected, selected_count);
        }
        index++;
    }
    if (month->n_incomplete > *total) *total = month->n_incomplete;
}

static void view_month_put_more_note(rows *builder, uint32_t more) {
    view_month_line line;
    if (more == 0) return;
    view_month_open(&line);
    view_month_count(&line, more, "more night is not complete.", "more nights are not complete.");
    rows_begin(builder, VIEW_MONTH_SHAPE_SHORT);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_tocome_note(rows *builder, uint32_t to_come) {
    view_month_line line;
    if (to_come == 0) return;
    view_month_open(&line);
    view_month_count(&line, to_come, "night to come is not in it yet.", "nights to come are not in it yet.");
    rows_begin(builder, VIEW_MONTH_SHAPE_NOTE);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_ahead_note(rows *builder, const char *before, int64_t cents, const char *after) {
    view_month_line line;
    if (cents == 0) return;
    view_month_open(&line);
    view_month_say(&line, before);
    view_month_money(&line, cents);
    view_month_say(&line, after);
    rows_begin(builder, VIEW_MONTH_SHAPE_NOTE);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_ahead_notes(rows *builder, const costs_month *month) {
    if (!month->has_lines) return;
    view_month_put_ahead_note(builder, "", month->ahead_cents, " is entered for later days and not in it yet.");
    view_month_put_ahead_note(builder, "Investments of ", month->ahead_below_cents, " are entered for later days.");
}

static void view_month_put_receipts_note(rows *builder, const costs_month *month) {
    view_month_line line;
    int32_t newest = 0;
    if (month->n_not_final == 0) return;
    for (uint32_t index = 0; index < view_month_nights(month); index++) {
        const costs_month_night *night = &month->night[index];
        if (!night->final && night->day > newest) newest = night->day;
    }
    view_month_open(&line);
    view_month_say(&line, "Receipts of ");
    view_month_say_long_day(&line, newest);
    if (month->n_not_final > 1) {
        view_month_say(&line, " and ");
        view_month_count(&line, month->n_not_final - 1u, "more night", "more nights");
    }
    view_month_say(&line, " can still come in.");
    rows_begin(builder, VIEW_MONTH_SHAPE_SHORT);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_goods_note(rows *builder, const costs_month *month) {
    if (!month->has_lines || !month->left_known || month->goods.known) return;
    view_month_put_row_words(builder, VIEW_MONTH_SHAPE_SHORT, "What the goods cost is not known yet.");
}

static void view_month_put_gaps_note(rows *builder, uint16_t gaps) {
    if ((gaps & (COSTS_MONTH_GAP_LIMIT | COSTS_MONTH_GAP_OVERFLOW)) == 0) return;
    rows_begin(builder, VIEW_MONTH_SHAPE_NOTE);
    view_month_put_words(builder, VIEW_MONTH_KEY_TEXT, "More than can be counted in one month.");
}

uint32_t view_month_unknown_month_rows(const costs_month *month) {
    uint32_t count = view_month_rows(month);
    uint32_t unknown = 0;
    for (uint32_t index = 0; index < count; index++) unknown += !month->row[index].below && !month->row[index].known ? 1u : 0u;
    return unknown;
}

static void view_month_put_unknown_note(rows *builder, const costs_book *book, uint32_t cost) {
    view_month_line line;
    core_str_t name = view_month_line_name(book, cost);
    view_month_open(&line);
    core_buf_put(&line.out, name.ptr, name.len);
    view_month_say(&line, " is not known yet.");
    rows_begin(builder, VIEW_MONTH_SHAPE_SHORT);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_unknown_notes(rows *builder, const view_month_sheet_read *read) {
    uint32_t count = view_month_rows(read->month);
    uint32_t unknown = view_month_unknown_month_rows(read->month);
    uint32_t said = 0;
    view_month_line line;
    for (uint32_t index = 0; index < count && said < VIEW_MONTH_NEWEST_NOTES; index++) {
        const costs_night_row *row = &read->month->row[index];
        if (row->below || row->known) continue;
        view_month_put_unknown_note(builder, read->book, row->line);
        said++;
    }
    if (unknown <= said) return;
    view_month_open(&line);
    view_month_count(&line, unknown - said, "more cost of the month is not known yet.", "more costs of the month are not known yet.");
    rows_begin(builder, VIEW_MONTH_SHAPE_SHORT);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

void view_month_fill_notes(rows *builder, const view_month_sheet_read *read) {
    const costs_month *month = read->month;
    uint32_t selected[VIEW_MONTH_NEWEST_NOTES] = {0};
    uint32_t selected_count = 0;
    uint32_t total = 0;
    uint32_t position = 0;
    if (month->has_lines) view_month_put_unknown_notes(builder, read);
    if (month->has_lines) view_month_collect_newest(month, selected, &selected_count, &total);
    while (position < selected_count) {
        view_month_put_incomplete_note(builder, &month->night[selected[selected_count - 1u - position]]);
        position++;
    }
    if (total > selected_count) view_month_put_more_note(builder, total - selected_count);
    view_month_put_goods_note(builder, month);
    view_month_put_receipts_note(builder, month);
    view_month_put_tocome_note(builder, month->n_to_come);
    view_month_put_ahead_notes(builder, month);
    view_month_put_gaps_note(builder, month->gaps);
}
