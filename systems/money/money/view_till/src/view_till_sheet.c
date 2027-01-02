#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/money/view_till/src/view_till_part.h"

enum {
    VIEW_TILL_SHORTEST_MONTH = 28,
    VIEW_TILL_LINK_BYTES = 32
};

static const int64_t view_till_cents_most = 9007199254740991;

static int32_t view_till_month_last(int32_t first) {
    int32_t next = first + VIEW_TILL_SHORTEST_MONTH;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    return next - 1;
}

static bool view_till_gross(const money_sales_shared_night *sales, int64_t *gross) {
    int64_t sum = 0;
    if (__builtin_add_overflow(sales->bar_cents, sales->door_cents, &sum)) return false;
    if (__builtin_add_overflow(sum, sales->other_reg_cents, gross)) return false;
    return *gross >= -view_till_cents_most && *gross <= view_till_cents_most;
}

static void view_till_push(view_till_days *days, const money_sales_shared_night *sales, int32_t day, uint8_t state) {
    int64_t gross = 0;
    bool known = view_till_gross(sales, &gross);
    if (days->count >= VIEW_TILL_DAYS_MAX) return;
    days->rows[days->count] = (view_till_day){.income_cents = known ? gross : 0, .receipts = sales->receipts,
                                              .voided = sales->voided, .day = day, .state = state, .income_known = known};
    days->count++;
    if (state == VIEW_TILL_STATE_OPEN) days->open_count++;
}

static bool view_till_is_marked_till(const costs_night_input *input, const costs_night_scratch *gathered,
                                     const money_sales_shared_night *sales) {
    if (gathered->n_events != 0u || sales == NULL || sales->source == MONEY_SOURCE_NONE) return false;
    return costs_day_said(input->book, input->day) == MONEY_COSTS_DAY_IS_TILL;
}

typedef struct view_till_scan {
    const costs_month_input *input;
    costs_month_scratch *scratch;
    view_till_days *out;
    int32_t upto;
    uint32_t till_mask;
} view_till_scan;

static void view_till_scan_open(view_till_scan *scan) {
    for (int32_t day = scan->input->first; day <= scan->upto; day++) {
        costs_night_input one = {.book = scan->input->book, .venue = scan->input->venue, .sales = scan->input->sales,
                                 .picked = &scan->scratch->picked, .day = day};
        const money_sales_shared_night *sales = money_sales_shared_night_of(scan->input->sales, day);
        costs_night_gather(&one, &scan->scratch->gathered);
        if (costs_night_day_open(&one, &scan->scratch->gathered) && sales != NULL) {
            view_till_push(scan->out, sales, day, VIEW_TILL_STATE_OPEN);
        } else if (view_till_is_marked_till(&one, &scan->scratch->gathered, sales)) {
            scan->till_mask |= UINT32_C(1) << (uint32_t)(day - scan->input->first);
        }
    }
}

static void view_till_append_till(const costs_month_input *input, uint32_t till_mask, view_till_days *out) {
    for (uint32_t offset = 0u; offset < VIEW_TILL_DAYS_MAX; offset++) {
        int32_t day = input->first + (int32_t)offset;
        const money_sales_shared_night *sales;
        if (((till_mask >> offset) & UINT32_C(1)) == 0u) continue;
        sales = money_sales_shared_night_of(input->sales, day);
        if (sales != NULL) view_till_push(out, sales, day, VIEW_TILL_STATE_TILL);
    }
}

static bool view_till_input_valid(const costs_month_input *input, const costs_month_scratch *scratch) {
    if (input == NULL || scratch == NULL || input->book == NULL || input->venue == NULL || input->sales == NULL) return false;
    if (input->first < MONEY_COSTS_DAYS_FIRST || input->first > VIEW_TILL_SHEET_DAY_MAX) return false;
    return costs_month_start(input->first) && input->tonight > input->first;
}

void view_till_find(const costs_month_input *input, costs_month_scratch *scratch, view_till_days *out) {
    int32_t last;
    view_till_scan scan;
    if (out == NULL) return;
    memset(out, 0, sizeof *out);
    if (!view_till_input_valid(input, scratch)) return;
    last = view_till_month_last(input->first);
    scan = (view_till_scan){.input = input, .scratch = scratch, .out = out,
                            .upto = input->tonight - 1 < last ? input->tonight - 1 : last};
    costs_pick(input->book, input->first, last, &scratch->picked);
    view_till_scan_open(&scan);
    view_till_append_till(input, scan.till_mask, out);
}

bool view_till_sheet_has(const view_till_days *days, uint32_t part) {
    if (days == NULL) return false;
    if (part == VIEW_TILL_PART_OPEN) return days->open_count > 0u;
    if (part == VIEW_TILL_PART_ALL) return days->count > 0u;
    return false;
}

static void view_till_put_link(rows *builder, const char *date, size_t length) {
    char link[VIEW_TILL_LINK_BYTES];
    core_buf_t out;
    if (!core_buf_init(&out, link, sizeof link)) return;
    core_buf_put_str(&out, core_str_from_cstr("night:"));
    core_buf_put(&out, date, length);
    rows_text(builder, VIEW_TILL_KEY_TO_NIGHT, core_buf_str(&out));
}

static void view_till_put_row(rows *builder, const view_till_day *entry) {
    char date[WORDS_DATE_BYTES];
    size_t length = words_date_text(entry->day, date, sizeof date);
    const char *state = entry->state == VIEW_TILL_STATE_OPEN ? "open" : "till";
    if (length != WORDS_DATE_BYTES) return;
    rows_begin(builder, VIEW_TILL_SHAPE_ROOT);
    rows_text(builder, VIEW_TILL_KEY_ID, (core_str_t){date, length});
    rows_signed(builder, VIEW_TILL_KEY_DAY, entry->day);
    rows_text(builder, VIEW_TILL_KEY_STATE, core_str_from_cstr(state));
    if (entry->income_known) rows_cents(builder, VIEW_TILL_KEY_INCOME, entry->income_cents);
    rows_unsigned(builder, VIEW_TILL_KEY_RECEIPTS, entry->receipts);
    if (entry->voided != 0u) rows_unsigned(builder, VIEW_TILL_KEY_VOIDED, entry->voided);
    view_till_put_link(builder, date, length);
}

static void view_till_fill(rows *builder, const void *subject) {
    const view_till_sheet_read *read = subject;
    uint32_t count = read->days->count < VIEW_TILL_DAYS_MAX ? read->days->count : VIEW_TILL_DAYS_MAX;
    for (uint32_t index = 0u; index < count; index++) {
        const view_till_day *entry = &read->days->rows[index];
        if (read->part == VIEW_TILL_PART_OPEN && entry->state != VIEW_TILL_STATE_OPEN) continue;
        if (entry->day < VIEW_TILL_SHEET_DAY_MIN || entry->day > VIEW_TILL_SHEET_DAY_MAX) continue;
        view_till_put_row(builder, entry);
    }
}

static bool view_till_read_valid(const view_till_sheet_read *read) {
    if (read == NULL || read->days == NULL) return false;
    if (read->first < VIEW_TILL_SHEET_DAY_MIN || read->first > VIEW_TILL_SHEET_DAY_MAX) return false;
    return read->part == VIEW_TILL_PART_OPEN || read->part == VIEW_TILL_PART_ALL;
}

bool view_till_sheet_collect(const view_till_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = view_till_fill, .subject = read};
    if (bytes != NULL) *bytes = 0u;
    if (!view_till_read_valid(read) || place == NULL || bytes == NULL) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
