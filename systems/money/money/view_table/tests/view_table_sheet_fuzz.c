#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/money/view_table/view_table_sheet.h"

enum {
    FUZZ_FIRST = 20819,
    FUZZ_NIGHTS = 10,
    FUZZ_JSON_BYTES = 262144,
    FUZZ_ARENA_BYTES = 262144,
    FUZZ_EVENING_S = 36000,
    FUZZ_LENGTH_S = 21600
};

typedef struct fuzz_feed {
    const uint8_t *bytes;
    size_t left;
} fuzz_feed;

static costs_book fuzz_book;
static money_venue_venue fuzz_venue;
static money_sales_shared_sales fuzz_sales;
static costs_month fuzz_month;
static costs_gaps fuzz_gaps;
static view_table_scratch fuzz_scratch;
static unsigned char fuzz_reply[ROWS_TAIL_MAX];
static char fuzz_json[FUZZ_JSON_BYTES];
static unsigned char fuzz_arena_bytes[FUZZ_ARENA_BYTES];
static face_words fuzz_words;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take_byte(fuzz_feed *source) {
    if (source->left == 0u) return 0u;
    source->left--;
    return *source->bytes++;
}

static void fuzz_add_position(uint32_t *fact, uint32_t idx) {
    costs_position *pos = &fuzz_book.position[fuzz_book.n_positions++];
    pos->fact = (*fact)++;
    pos->line = idx + 1u;
    pos->since_day = FUZZ_FIRST - 10;
    pos->position = (uint8_t)((idx % 8u) + 1u);
    pos->state = MONEY_COSTS_POSITION_IS_SET;
}

static void fuzz_add_rate(fuzz_feed *source, uint32_t *fact, uint32_t idx) {
    money_costs_rate_set *rate = &fuzz_book.rate[fuzz_book.n_rates++].said;
    int64_t cents = (int64_t)(take_byte(source) + 1u) * 100;
    rate->fact = (*fact)++;
    rate->line = idx + 1u;
    rate->since_day = FUZZ_FIRST - 10;
    rate->amount_days = MONEY_COSTS_WEEKDAYS_ALL;
    rate->state = MONEY_COSTS_RATE_IS_SET;
    rate->estimated = (uint8_t)(take_byte(source) & 1u);
    for (uint32_t weekday = 0u; weekday < MONEY_COSTS_WEEKDAYS; weekday++) rate->amounts[weekday] = cents;
}

static void fill_one_line(fuzz_feed *source, uint32_t *fact, uint32_t idx, uint32_t nightly) {
    char label[16];
    core_buf_t out;
    costs_line *line = &fuzz_book.line[idx];
    require(core_buf_init(&out, label, sizeof label));
    core_buf_put_char(&out, 'F');
    core_buf_put_u64(&out, idx);
    line->fact = (*fact)++;
    line->added_day = FUZZ_FIRST - 10;
    line->how = idx < nightly ? (uint8_t)(MONEY_COSTS_PER_PERSON_NIGHT + (take_byte(source) % 3u)) : MONEY_COSTS_PER_MONTH;
    line->result = MONEY_COSTS_IS_COST;
    line->name_bytes = (uint16_t)core_buf_len(&out);
    memcpy(line->name, core_buf_str(&out).ptr, core_buf_len(&out));
    if (idx < nightly && (take_byte(source) & 1u) != 0u) fuzz_add_position(fact, idx);
    if (idx >= nightly && (take_byte(source) & 1u) != 0u) fuzz_add_rate(source, fact, idx);
}

static void fill_book(fuzz_feed *source, uint32_t nightly, uint32_t monthly) {
    uint32_t fact = 1u;
    for (uint32_t idx = 0u; idx < nightly + monthly; idx++) fill_one_line(source, &fact, idx, nightly);
    fuzz_book.n_lines = nightly + monthly;
    fuzz_book.last_fact = fact;
}

typedef struct fuzz_entry_spec {
    uint32_t line;
    int32_t day;
    uint8_t amount;
    uint8_t offset;
} fuzz_entry_spec;

static void fuzz_add_entry(uint32_t *fact, fuzz_entry_spec spec) {
    money_costs_entry_set *entry = &fuzz_book.entry[fuzz_book.n_entries++].said;
    entry->fact = (*fact)++;
    entry->line = spec.line;
    entry->day = spec.day;
    entry->state = MONEY_COSTS_ENTRY_REAL;
    entry->amount_cents = (int64_t)spec.amount * 100;
    memset(entry->event, (unsigned char)(spec.offset + 1u), MONEY_COSTS_ID_BYTES);
}

static void fill_one_day(fuzz_feed *source, uint32_t *fact, uint32_t offset, uint32_t nightly) {
    int32_t day = FUZZ_FIRST + (int32_t)offset;
    money_venue_event *event = &fuzz_venue.calendar.events[fuzz_venue.calendar.n_events++];
    int64_t start = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + FUZZ_EVENING_S;
    event->used = 1u;
    event->core.brand = 1u;
    event->core.start_utc = start;
    event->core.end_utc = start + FUZZ_LENGTH_S;
    memset(event->core.event_id, (unsigned char)(offset + 1u), MONEY_VENUE_ID_BYTES);
    memcpy(event->name, "Fuzz", 4);
    for (uint32_t idx = 0u; idx < nightly; idx++) {
        if ((take_byte(source) & 1u) != 0u) {
            fuzz_entry_spec spec = {.line = idx + 1u, .day = day, .amount = take_byte(source), .offset = (uint8_t)offset};
            fuzz_add_entry(fact, spec);
        }
    }
}

static void fill_days(fuzz_feed *source, uint32_t nightly) {
    uint32_t fact = fuzz_book.last_fact;
    for (uint32_t offset = 0u; offset < FUZZ_NIGHTS; offset++) {
        if ((take_byte(source) & 1u) != 0u) fill_one_day(source, &fact, offset, nightly);
    }
    fuzz_book.last_fact = fact;
}

static core_str_t fuzz_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const rows_table *fuzz_table(uint32_t part) {
    if (part == VIEW_TABLE_PART_HEAD) return &view_table_head_table;
    if (part == VIEW_TABLE_PART_BILLS) return &view_table_bills_table;
    if (part == VIEW_TABLE_PART_SUGS) return &view_table_sugs_table;
    return &view_table_nights_table;
}

static core_str_t render_rows_json(uint32_t bytes, uint32_t part, core_buf_t *out) {
    rows_data data;
    rows_place loose = {0};
    rows_place row = {0};
    json_writer_t writer;
    const rows_words words = {.place = fuzz_json, .capacity = sizeof fuzz_json - 1u, .shown = fuzz_shown,
                              .context = &fuzz_words, .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    uint32_t count = 0u;
    require(rows_data_open(&data, fuzz_reply, bytes, fuzz_table(part)));
    require(!rows_data_unnamed(&data, &loose) && !rows_data_idless(&data, &loose));
    core_buf_put_char(out, '[');
    while (rows_data_next(&data, &row)) {
        if (count > 0u) core_buf_put_char(out, ',');
        require(json_w_init(&writer, out) && rows_data_write(&data, row, &words, &writer) && json_w_done(&writer));
        count++;
    }
    core_buf_put_char(out, ']');
    require(!core_buf_overflow(out));
    return core_buf_str(out);
}

static const json_value_t *collect_json(const costs_month_input *input, uint32_t part, core_arena_t *arena) {
    view_table_sheet_read read = {.input = input, .month = &fuzz_month, .gaps = &fuzz_gaps, .scratch = &fuzz_scratch, .part = part};
    uint32_t bytes = 0u;
    core_buf_t out;
    const json_value_t *root = NULL;
    json_limits_t limits = {.max_depth = 16, .max_input = FUZZ_JSON_BYTES, .max_string = 1024, .max_elements = 16384};
    require(view_table_sheet_collect(&read, fuzz_reply, sizeof fuzz_reply, &bytes));
    if (bytes == 0u) return NULL;
    require(core_buf_init(&out, fuzz_json, sizeof fuzz_json - 1u));
    require(json_parse(arena, render_rows_json(bytes, part, &out), &limits, (json_output_t){&root, NULL}) == JSON_OK);
    return root;
}

static int64_t sum_fuzz_night(const json_value_t *row, uint32_t cols) {
    char key[24];
    int64_t row_sum = 0;
    for (uint32_t col = 0u; col < cols; col++) {
        int64_t cents = 0;
        (void)snprintf(key, sizeof key, "cost_%u_cents", col + 1u);
        if (!json_get_i64(json_obj_get(row, core_str_from_cstr(key)), &cents)) continue;
        row_sum += cents;
    }
    return row_sum;
}

static uint32_t head_col_count(const json_value_t *head) {
    char key[16];
    core_str_t name = {0};
    if (json_len(head) != 1u) return 0u;
    uint32_t cols = 0u;
    while (cols < VIEW_TABLE_COLUMNS_MAX) {
        (void)snprintf(key, sizeof key, "name_%u", cols + 1u);
        if (!json_get_str(json_obj_get(json_at(head, 0u), core_str_from_cstr(key)), &name)) break;
        cols++;
    }
    return cols;
}

static void check_reconcile(const json_value_t *nights, const json_value_t *head, const json_value_t *bills, uint32_t nightly) {
    uint32_t cols = head_col_count(head);
    int64_t nights_sum = 0;
    int64_t bills_sum = 0;
    for (size_t idx = 0u; idx < json_len(nights); idx++) {
        int64_t row_sum = sum_fuzz_night(json_at(nights, idx), cols);
        if (nightly <= VIEW_TABLE_COLUMNS_MAX) require(row_sum == fuzz_month.night[fuzz_month.n_nights - 1u - (uint32_t)idx].cost_cents);
        nights_sum += row_sum;
    }
    if (nightly <= VIEW_TABLE_COLUMNS_MAX && fuzz_month.sums_known) require(nights_sum == fuzz_month.night_cents);
    for (size_t idx = 0u; idx < json_len(bills); idx++) {
        bool known = false;
        int64_t cents = 0;
        require(json_get_bool(json_obj_get(json_at(bills, idx), core_str_from_cstr("known")), &known));
        if (known && json_get_i64(json_obj_get(json_at(bills, idx), core_str_from_cstr("cost_cents")), &cents)) bills_sum += cents;
    }
    if (fuzz_month.sums_known) require(bills_sum == fuzz_month.month_cents);
}

static void fuzz_run_once(const costs_month_input *input, uint32_t nightly) {
    core_arena_t arena;
    costs_month_reckon(input, &fuzz_scratch.month_work, &fuzz_month);
    costs_gaps_find(input, &fuzz_scratch.month_work, &fuzz_gaps);
    require(core_arena_init(&arena, fuzz_arena_bytes, sizeof fuzz_arena_bytes));
    const json_value_t *nights = collect_json(input, VIEW_TABLE_PART_NIGHTS, &arena);
    const json_value_t *head = collect_json(input, VIEW_TABLE_PART_HEAD, &arena);
    const json_value_t *bills = collect_json(input, VIEW_TABLE_PART_BILLS, &arena);
    check_reconcile(nights, head, bills, nightly);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_feed source = {.bytes = data, .left = size};
    uint32_t nightly = 1u + (uint32_t)(take_byte(&source) % 14u);
    uint32_t monthly = (uint32_t)(take_byte(&source) % 6u);
    costs_month_input input = {.book = &fuzz_book, .venue = &fuzz_venue, .sales = &fuzz_sales,
                               .first = FUZZ_FIRST, .tonight = FUZZ_FIRST + FUZZ_NIGHTS};
    memset(&fuzz_book, 0, sizeof fuzz_book);
    memset(&fuzz_venue, 0, sizeof fuzz_venue);
    memset(&fuzz_sales, 0, sizeof fuzz_sales);
    fuzz_words.base_offset_s = 7200;
    fill_book(&source, nightly, monthly);
    fill_days(&source, nightly);
    fuzz_run_once(&input, nightly);
    return 0;
}
