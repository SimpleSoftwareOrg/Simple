#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"

enum { FUZZ_FIRST = 20819, FUZZ_JSON_BYTES = 131072, FUZZ_NAME_BYTES = 8, FUZZ_SECONDS_DAY = 86400, FUZZ_NOON_UTC = 36000, FUZZ_LENGTH_S = 21600 };

typedef struct view_gaps_fuzz_feed {
    const uint8_t *bytes;
    size_t left;
} view_gaps_fuzz_feed;

static costs_book view_gaps_fuzz_book;
static money_venue_venue view_gaps_fuzz_venue;
static costs_month view_gaps_fuzz_month;
static costs_gaps view_gaps_fuzz_gaps;
static unsigned char view_gaps_fuzz_reply[ROWS_TAIL_MAX];
static char view_gaps_fuzz_json[FUZZ_JSON_BYTES];
static bool view_gaps_fuzz_ready;
static face_words view_gaps_fuzz_words;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void view_gaps_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t view_gaps_fuzz_take(view_gaps_fuzz_feed *source) {
    if (source->left == 0) return 0;
    source->left--;
    return *source->bytes++;
}

static uint32_t view_gaps_fuzz_word(view_gaps_fuzz_feed *source) {
    uint32_t value = view_gaps_fuzz_take(source);
    value = value << 8u | view_gaps_fuzz_take(source);
    value = value << 8u | view_gaps_fuzz_take(source);
    return value << 8u | view_gaps_fuzz_take(source);
}

static int64_t view_gaps_fuzz_amount(view_gaps_fuzz_feed *source) {
    uint64_t bits = 0;
    int64_t value = 0;
    for (uint32_t index = 0; index < 8u; index++) bits = bits << 8u | view_gaps_fuzz_take(source);
    (void)memcpy(&value, &bits, sizeof value);
    return value;
}

static void view_gaps_fuzz_event(void) {
    money_venue_event *event = &view_gaps_fuzz_venue.calendar.events[0];
    int64_t start = (int64_t)FUZZ_FIRST * FUZZ_SECONDS_DAY + FUZZ_NOON_UTC;
    event->used = 1;
    event->core.brand = 1;
    event->core.status = 1;
    event->core.start_utc = start;
    event->core.end_utc = start + FUZZ_LENGTH_S;
    (void)memcpy(event->name, "FuzzGig", 7);
    view_gaps_fuzz_venue.calendar.n_events = 1;
}

static void view_gaps_fuzz_begin(void) {
    static const uint8_t hows[4] = {MONEY_COSTS_PER_HOUR, MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_PER_MONTH};
    static const char name[FUZZ_NAME_BYTES + 1] = "FuzzCost";
    view_gaps_fuzz_book.n_lines = 4;
    for (uint32_t index = 0; index < 4u; index++) {
        costs_line *said = &view_gaps_fuzz_book.line[index];
        said->how = hows[index];
        said->result = MONEY_COSTS_IS_COST;
        said->name_bytes = FUZZ_NAME_BYTES;
        (void)memcpy(said->name, name, FUZZ_NAME_BYTES);
    }
    view_gaps_fuzz_event();
    view_gaps_fuzz_words.base_offset_s = 7200;
    view_gaps_fuzz_ready = true;
}

static void view_gaps_fuzz_fill_gap(costs_gap *gap, uint32_t index, view_gaps_fuzz_feed *source) {
    gap->each_cents = view_gaps_fuzz_amount(source);
    gap->each_number = (uint64_t)view_gaps_fuzz_amount(source);
    gap->nights = view_gaps_fuzz_word(source);
    gap->entries = view_gaps_fuzz_word(source);
    gap->since_day = (int32_t)view_gaps_fuzz_word(source);
    gap->kind = (uint8_t)(view_gaps_fuzz_take(source) % 4u);
    gap->n_lines = (uint8_t)(view_gaps_fuzz_take(source) % (COSTS_GAP_LINES_MAX + 2u));
    gap->suggested = (view_gaps_fuzz_take(source) & 1u) != 0;
    gap->priced = (view_gaps_fuzz_take(source) & 1u) != 0;
    for (uint32_t slot = 0; slot < COSTS_GAP_LINES_MAX; slot++) gap->line[slot] = view_gaps_fuzz_take(source) % 6u;
    (void)snprintf(gap->key, sizeof gap->key, "g%u", index);
}

static void view_gaps_fuzz_fill(view_gaps_fuzz_feed *source) {
    memset(&view_gaps_fuzz_month, 0, sizeof view_gaps_fuzz_month);
    memset(&view_gaps_fuzz_gaps, 0, sizeof view_gaps_fuzz_gaps);
    uint32_t nights = view_gaps_fuzz_take(source) % (COSTS_MONTH_NIGHTS_CAP + 1u);
    for (uint32_t index = 0; index < nights; index++) {
        view_gaps_fuzz_month.night[index].day = FUZZ_FIRST + (int32_t)(view_gaps_fuzz_take(source) % 31u);
        view_gaps_fuzz_month.night[index].took_place = (view_gaps_fuzz_take(source) & 1u) != 0;
    }
    view_gaps_fuzz_month.n_nights = nights;
    uint32_t count = view_gaps_fuzz_take(source) % (COSTS_GAPS_MAX + 2u);
    uint32_t fill = count < COSTS_GAPS_MAX ? count : COSTS_GAPS_MAX;
    for (uint32_t index = 0; index < fill; index++) view_gaps_fuzz_fill_gap(&view_gaps_fuzz_gaps.gap[index], index, source);
    view_gaps_fuzz_gaps.count = count;
}

static core_str_t view_gaps_fuzz_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void view_gaps_fuzz_rows(rows_data *data, const rows_words *words) {
    rows_place row = {0};
    core_buf_t out;
    json_writer_t writer;
    while (rows_data_next(data, &row)) {
        view_gaps_fuzz_require(core_buf_init(&out, view_gaps_fuzz_json, sizeof view_gaps_fuzz_json - 1u));
        view_gaps_fuzz_require(json_w_init(&writer, &out));
        view_gaps_fuzz_require(rows_data_write(data, row, words, &writer));
        view_gaps_fuzz_require(json_w_done(&writer));
    }
}

static void view_gaps_fuzz_check(const view_gaps_sheet_read *read) {
    const rows_words words = {.place = view_gaps_fuzz_json, .capacity = sizeof view_gaps_fuzz_json - 1u,
                              .shown = view_gaps_fuzz_shown, .context = &view_gaps_fuzz_words,
                              .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    rows_data data;
    rows_place loose = {0};
    uint32_t bytes = 0;
    view_gaps_fuzz_require(view_gaps_sheet_collect(read, view_gaps_fuzz_reply, sizeof view_gaps_fuzz_reply, &bytes));
    view_gaps_fuzz_require(bytes <= ROWS_TAIL_MAX);
    if (bytes == 0) return;
    view_gaps_fuzz_require(rows_data_open(&data, view_gaps_fuzz_reply, bytes, &view_gaps_sheet_table));
    view_gaps_fuzz_require(!rows_data_unnamed(&data, &loose) && !rows_data_idless(&data, &loose));
    view_gaps_fuzz_rows(&data, &words);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    view_gaps_fuzz_feed source = {.bytes = data, .left = size};
    uint32_t part = (view_gaps_fuzz_take(&source) & 1u) != 0 ? VIEW_GAPS_PART_SUM : VIEW_GAPS_PART_QUESTIONS;
    uint32_t limit = (view_gaps_fuzz_take(&source) & 1u) != 0 ? 1u : 0u;
    uint32_t skip = view_gaps_fuzz_take(&source) % 66u;
    char after[16] = {0};
    if (!view_gaps_fuzz_ready) view_gaps_fuzz_begin();
    view_gaps_fuzz_fill(&source);
    if (skip > 0) (void)snprintf(after, sizeof after, "g%u", skip - 1u);
    view_gaps_sheet_read read = {.book = &view_gaps_fuzz_book, .venue = &view_gaps_fuzz_venue,
                                 .month = &view_gaps_fuzz_month, .gaps = &view_gaps_fuzz_gaps,
                                 .after = core_str_from_cstr(after), .first = FUZZ_FIRST, .part = part, .limit = limit};
    view_gaps_fuzz_check(&read);
    return 0;
}
