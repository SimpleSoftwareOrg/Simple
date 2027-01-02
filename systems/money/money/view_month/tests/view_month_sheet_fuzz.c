#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum {
    FUZZ_FIRST = 20819,
    FUZZ_JSON_BYTES = 131072,
    FUZZ_NAME_BYTES = 9,
    FUZZ_SECONDS_DAY = 86400,
    FUZZ_NOON_UTC = 36000,
    FUZZ_LENGTH_S = 21600,
    FUZZ_EVENT_CANCELLED = 3
};

typedef struct view_month_fuzz_feed {
    const uint8_t *bytes;
    size_t left;
} view_month_fuzz_feed;

static costs_book view_month_fuzz_book;
static money_venue_venue view_month_fuzz_venue;
static costs_month view_month_fuzz_month;
static unsigned char view_month_fuzz_reply[ROWS_TAIL_MAX];
static char view_month_fuzz_json[FUZZ_JSON_BYTES];
static bool view_month_fuzz_ready;
static face_words view_month_fuzz_words;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void view_month_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t view_month_fuzz_take(view_month_fuzz_feed *source) {
    if (source->left == 0) return 0;
    source->left--;
    return *source->bytes++;
}

static uint32_t view_month_fuzz_count(view_month_fuzz_feed *source, uint32_t cap) {
    uint32_t value = view_month_fuzz_take(source);
    return value % (cap + 1u);
}

static uint32_t view_month_fuzz_word(view_month_fuzz_feed *source) {
    uint32_t value = view_month_fuzz_take(source);
    value = value << 8u | view_month_fuzz_take(source);
    value = value << 8u | view_month_fuzz_take(source);
    return value << 8u | view_month_fuzz_take(source);
}

static int64_t view_month_fuzz_amount(view_month_fuzz_feed *source) {
    uint64_t bits = 0;
    int64_t value = 0;
    uint32_t index = 0;
    while (index < 8u) {
        bits = bits << 8u | view_month_fuzz_take(source);
        index++;
    }
    (void)memcpy(&value, &bits, sizeof value);
    return value;
}

static int32_t view_month_fuzz_later(view_month_fuzz_feed *source, uint32_t index) {
    int32_t gap = view_month_fuzz_take(source) % 2;
    return index == 0 ? FUZZ_FIRST + gap : view_month_fuzz_month.night[index - 1u].day + 1 + gap;
}

static bool view_month_fuzz_flag(view_month_fuzz_feed *source) {
    return view_month_fuzz_take(source) % 2u != 0;
}

static void view_month_fuzz_set_line(uint32_t line, uint8_t result) {
    static const char name[FUZZ_NAME_BYTES + 1] = "Fuzz cost";
    costs_line *said = &view_month_fuzz_book.line[line - 1];
    said->how = MONEY_COSTS_PER_MONTH;
    said->result = result;
    said->name_bytes = FUZZ_NAME_BYTES;
    (void)memcpy(said->name, name, FUZZ_NAME_BYTES);
}

static void view_month_fuzz_set_event(uint32_t index, uint8_t status) {
    money_venue_event *event = &view_month_fuzz_venue.calendar.events[index];
    static const char name[FUZZ_NAME_BYTES + 1] = "Fuzz gig";
    int64_t start = (int64_t)FUZZ_FIRST * FUZZ_SECONDS_DAY + FUZZ_NOON_UTC;
    event->used = 1;
    event->core.brand = 1;
    event->core.status = status;
    event->core.start_utc = start;
    event->core.end_utc = start + FUZZ_LENGTH_S;
    (void)memcpy(event->name, name, FUZZ_NAME_BYTES);
}

static void view_month_fuzz_begin(void) {
    uint32_t index = 0;
    view_month_fuzz_book.n_lines = 4;
    while (index < 4u) {
        view_month_fuzz_set_line(index + 1u, (uint8_t)(index + 1u));
        index++;
    }
    view_month_fuzz_set_event(0, 1);
    view_month_fuzz_set_event(1, FUZZ_EVENT_CANCELLED);
    view_month_fuzz_venue.calendar.n_events = 2;
    view_month_fuzz_words.base_offset_s = 7200;
    view_month_fuzz_ready = true;
}

static void view_month_fuzz_fill_night(costs_month_night *night, uint32_t index, view_month_fuzz_feed *source) {
    night->gross_cents = view_month_fuzz_amount(source);
    night->net_cents = view_month_fuzz_amount(source);
    night->cost_cents = view_month_fuzz_amount(source);
    night->left_cents = view_month_fuzz_amount(source);
    night->day = view_month_fuzz_later(source, index);
    night->missing = view_month_fuzz_word(source);
    night->reasons = view_month_fuzz_take(source);
    night->income_state = view_month_fuzz_take(source);
    night->left_known = view_month_fuzz_flag(source);
    night->estimated = view_month_fuzz_flag(source);
    night->took_place = view_month_fuzz_flag(source);
    night->final = view_month_fuzz_flag(source);
    night->only_till = view_month_fuzz_flag(source);
}

static void view_month_fuzz_fill_rows(costs_month *month, view_month_fuzz_feed *source) {
    uint32_t index = 0;
    while (index < COSTS_LINES_CAP) {
        month->row[index].line = view_month_fuzz_take(source) % 4u + 1u;
        month->row[index].cents = view_month_fuzz_amount(source);
        month->row[index].from = view_month_fuzz_take(source);
        month->row[index].known = view_month_fuzz_flag(source);
        month->row[index].estimated = view_month_fuzz_flag(source);
        month->row[index].below = view_month_fuzz_flag(source);
        month->below[index].line = view_month_fuzz_take(source) % 4u + 1u;
        month->below[index].cents = view_month_fuzz_amount(source);
        month->below[index].known = view_month_fuzz_flag(source);
        month->below[index].estimated = view_month_fuzz_flag(source);
        index++;
    }
}

static void view_month_fuzz_fill_counts(costs_month *month, view_month_fuzz_feed *source) {
    month->n_nights = view_month_fuzz_count(source, COSTS_MONTH_NIGHTS_CAP);
    month->n_rows = view_month_fuzz_count(source, COSTS_LINES_CAP);
    month->n_below = view_month_fuzz_count(source, COSTS_LINES_CAP);
    month->n_with_income = view_month_fuzz_word(source);
    month->n_incomplete = view_month_fuzz_word(source);
    month->n_to_come = view_month_fuzz_word(source);
    month->n_unknown_rows = view_month_fuzz_word(source);
    month->goods.net_cents = view_month_fuzz_amount(source);
    month->goods.nights_without = view_month_fuzz_word(source);
    month->goods.items_without_price = view_month_fuzz_word(source);
    month->goods.products_without_recipe = view_month_fuzz_word(source);
    month->goods.known = view_month_fuzz_flag(source);
}

static void view_month_fuzz_fill_sums(costs_month *month, view_month_fuzz_feed *source) {
    month->gross_cents = view_month_fuzz_amount(source);
    month->net_cents = view_month_fuzz_amount(source);
    month->tip_cents = view_month_fuzz_amount(source);
    month->night_cents = view_month_fuzz_amount(source);
    month->month_cents = view_month_fuzz_amount(source);
    month->left_cents = view_month_fuzz_amount(source);
    month->gaps = view_month_fuzz_take(source);
    month->net_known = view_month_fuzz_flag(source);
    month->sums_known = view_month_fuzz_flag(source);
    month->left_known = view_month_fuzz_flag(source);
    month->estimated = view_month_fuzz_flag(source);
    month->open = view_month_fuzz_flag(source);
    month->begun = view_month_fuzz_flag(source);
    month->has_lines = view_month_fuzz_flag(source);
    month->n_tips_known = view_month_fuzz_word(source);
    month->n_tips_unknown = view_month_fuzz_word(source);
}

static void view_month_fuzz_fill(costs_month *month, view_month_fuzz_feed *source) {
    uint32_t index = 0;
    (void)memset(month, 0, sizeof *month);
    while (index < COSTS_MONTH_NIGHTS_CAP) {
        view_month_fuzz_fill_night(&month->night[index], index, source);
        index++;
    }
    view_month_fuzz_fill_rows(month, source);
    view_month_fuzz_fill_counts(month, source);
    view_month_fuzz_fill_sums(month, source);
}

static core_str_t view_month_fuzz_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void view_month_fuzz_check_json(const view_month_sheet_read *read) {
    const rows_words words = {.place = view_month_fuzz_json, .capacity = sizeof view_month_fuzz_json - 1,
                              .shown = view_month_fuzz_shown, .context = &view_month_fuzz_words,
                              .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    rows_data data;
    rows_place row = {0};
    rows_place loose = {0};
    core_buf_t out;
    json_writer_t writer;
    uint32_t bytes = 0;
    view_month_fuzz_require(view_month_sheet_collect(read, view_month_fuzz_reply, sizeof view_month_fuzz_reply, &bytes));
    view_month_fuzz_require(bytes > 0 && bytes <= ROWS_TAIL_MAX);
    view_month_fuzz_require(rows_data_open(&data, view_month_fuzz_reply, bytes, &view_month_sheet_table));
    view_month_fuzz_require(!rows_data_unnamed(&data, &loose));
    view_month_fuzz_require(!rows_data_idless(&data, &loose));
    view_month_fuzz_require(rows_data_next(&data, &row));
    view_month_fuzz_require(core_buf_init(&out, view_month_fuzz_json, sizeof view_month_fuzz_json - 1));
    view_month_fuzz_require(json_w_init(&writer, &out));
    view_month_fuzz_require(rows_data_write(&data, row, &words, &writer));
    view_month_fuzz_require(json_w_done(&writer));
    view_month_fuzz_require(!rows_data_next(&data, &row));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    view_month_fuzz_feed source = {.bytes = data, .left = size};
    view_month_sheet_read read = {.book = &view_month_fuzz_book, .venue = &view_month_fuzz_venue,
                                  .month = &view_month_fuzz_month, .first = FUZZ_FIRST};
    if (!view_month_fuzz_ready) view_month_fuzz_begin();
    view_month_fuzz_fill(&view_month_fuzz_month, &source);
    view_month_fuzz_check_json(&read);
    return 0;
}
