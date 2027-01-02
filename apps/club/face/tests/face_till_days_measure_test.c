#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screenframe/screenframe.h"
#include "lib/view/screenweight/screenweight.h"
#include "systems/money/money/view_till/view_till_sheet.h"

enum {
    TILL_MEAS_FIRST = 20819,
    TILL_MEAS_OPEN = 12,
    TILL_MEAS_TILL = 6,
    TILL_MEAS_ARENA_BYTES = 262144,
    TILL_MEAS_JSON_BYTES = 65536,
    TILL_MEAS_OFFSET_S = 7200
};

static costs_book till_meas_book;
static money_venue_venue till_meas_venue;
static money_sales_shared_sales till_meas_sales;
static costs_month_scratch till_meas_scratch;
static view_till_days till_meas_days;
static unsigned char till_meas_reply[ROWS_TAIL_MAX];
static unsigned char till_meas_arena_bytes[TILL_MEAS_ARENA_BYTES];
static char till_meas_json[TILL_MEAS_JSON_BYTES];
static rows_data till_meas_data;
static rows_place till_meas_row;
static json_writer_t till_meas_writer;
static screenweight_bulk till_meas_bulk;

static void till_meas_setup(void) {
    memset(&till_meas_book, 0, sizeof till_meas_book);
    memset(&till_meas_venue, 0, sizeof till_meas_venue);
    memset(&till_meas_sales, 0, sizeof till_meas_sales);
    for (uint32_t idx = 0u; idx < TILL_MEAS_OPEN + TILL_MEAS_TILL; idx++) {
        int32_t day = TILL_MEAS_FIRST + (int32_t)idx;
        till_meas_sales.nights[idx] = (money_sales_shared_night){
            .night = day, .source = MONEY_SOURCE_RECEIPTS, .bar_cents = 1600 + (int64_t)idx * 100,
            .receipts = 2u + idx % 5u, .voided = idx % 3u};
        if (idx >= TILL_MEAS_OPEN) {
            till_meas_book.days[till_meas_book.n_days++] = (uint16_t)((uint32_t)(day - MONEY_COSTS_DAYS_FIRST) * 2u);
        }
    }
    till_meas_sales.n_nights = TILL_MEAS_OPEN + TILL_MEAS_TILL;
    costs_month_input input = {.book = &till_meas_book, .venue = &till_meas_venue, .sales = &till_meas_sales,
                               .first = TILL_MEAS_FIRST, .tonight = TILL_MEAS_FIRST + TILL_MEAS_OPEN + TILL_MEAS_TILL};
    view_till_find(&input, &till_meas_scratch, &till_meas_days);
}

static core_str_t till_meas_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool till_meas_write_rows(rows_data *data, const rows_words *words, core_buf_t *out) {
    uint32_t count = 0u;
    memset(&till_meas_row, 0, sizeof till_meas_row);
    core_buf_put_str(out, core_str_from_cstr("{\"days\":{\"rows\":["));
    while (rows_data_next(data, &till_meas_row)) {
        if (count++ > 0u) core_buf_put_char(out, ',');
        if (!json_w_init(&till_meas_writer, out) || !rows_data_write(data, till_meas_row, words, &till_meas_writer) ||
            !json_w_done(&till_meas_writer)) return false;
    }
    core_buf_put_str(out, core_str_from_cstr("]}}"));
    return !core_buf_overflow(out);
}

static bool till_meas_build_data(uint32_t part, core_buf_t *out, uint32_t *reply_bytes) {
    static face_words told = {.base_offset_s = TILL_MEAS_OFFSET_S};
    const rows_words words = {.place = till_meas_json, .capacity = sizeof till_meas_json - 1u, .shown = till_meas_shown,
                              .context = &told, .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    view_till_sheet_read read = {.days = &till_meas_days, .first = TILL_MEAS_FIRST, .part = part};
    if (!view_till_sheet_collect(&read, till_meas_reply, sizeof till_meas_reply, reply_bytes)) return false;
    if (!rows_data_open(&till_meas_data, till_meas_reply, *reply_bytes, &view_till_sheet_table)) return false;
    CORE_BUF_START(out, till_meas_json);
    return till_meas_write_rows(&till_meas_data, &words, out);
}

typedef struct till_meas_report {
    const json_value_t *doc;
    const screenweight_bulk *bulk;
    uint32_t wide;
    uint32_t part;
    uint32_t drawn_expected;
    uint32_t reply_bytes;
    size_t block_len;
} till_meas_report;

static bool till_meas_assert(ctest_t *test, const till_meas_report *rep) {
    size_t parts = json_len(json_obj_get(rep->doc, core_str_from_cstr("document")));
    printf("till_days wide=%u part=%u parts=%zu values=%llu bytes=%llu drawn=%u message=%llu reply=%u\n",
           rep->wide, rep->part, parts, (unsigned long long)rep->bulk->values, (unsigned long long)rep->bulk->bytes,
           rep->drawn_expected, (unsigned long long)(rep->bulk->written + rep->block_len), rep->reply_bytes);
    CHECK(test, parts <= 21u);
    CHECK(test, rep->bulk->values <= SCREENFRAME_ROOM_VALUES && rep->bulk->bytes <= SCREENFRAME_ROOM_BYTES);
    CHECK(test, rep->drawn_expected <= 360u && rep->bulk->written + rep->block_len <= SCREENFRAME_ROOM_MESSAGE);
    return rep->reply_bytes <= ROWS_TAIL_MAX;
}

static bool till_meas_check_width(ctest_t *test, uint32_t wide, uint32_t part, uint32_t drawn_expected) {
    core_str_t block = {0};
    core_arena_t arena;
    core_buf_t buf;
    const json_value_t *doc = NULL;
    const json_value_t *data = NULL;
    uint32_t reply_bytes = 0u;
    json_limits_t limits = {.max_depth = 16, .max_input = TILL_MEAS_JSON_BYTES, .max_string = 1024, .max_elements = 4096};
    if (!clubd_screens_standard(SCREENBOOK_BLOCK, core_str_from_cstr("till_days"), &block)) return false;
    CORE_ARENA_START(&arena, till_meas_arena_bytes);
    if (json_parse(&arena, block, NULL, (json_output_t){&doc, NULL}) != JSON_OK) return false;
    if (!till_meas_build_data(part, &buf, &reply_bytes)) return false;
    if (json_parse(&arena, core_buf_str(&buf), &limits, (json_output_t){&data, NULL}) != JSON_OK) return false;
    memset(&till_meas_bulk, 0, sizeof till_meas_bulk);
    if (!screenweight_bulk_of(&till_meas_bulk, data)) return false;
    till_meas_report rep = {.doc = doc, .bulk = &till_meas_bulk, .wide = wide, .part = part,
                            .drawn_expected = drawn_expected, .reply_bytes = reply_bytes, .block_len = block.len};
    return till_meas_assert(test, &rep);
}

static void t_measure_till_days_at_390_and_1280(ctest_t *test) {
    uint32_t open_drawn = 6u + TILL_MEAS_OPEN * 11u;
    uint32_t all_drawn = 6u + TILL_MEAS_OPEN * 11u + TILL_MEAS_TILL * 8u;
    till_meas_setup();
    CHECK_EQ_U64(test, till_meas_days.open_count, TILL_MEAS_OPEN);
    CHECK_EQ_U64(test, till_meas_days.count, TILL_MEAS_OPEN + TILL_MEAS_TILL);
    CHECK(test, till_meas_check_width(test, 390u, VIEW_TILL_PART_OPEN, open_drawn));
    CHECK(test, till_meas_check_width(test, 1280u, VIEW_TILL_PART_ALL, all_drawn));
}

CTEST_SUITE("face_till_days_measure",
            {"measure_till_days_at_390_and_1280", t_measure_till_days_at_390_and_1280})
