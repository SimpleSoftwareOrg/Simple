#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screendoc/judge/screendoc_judge.h"
#include "lib/view/screenframe/screenframe.h"
#include "lib/view/screenweight/screenweight.h"
#include "systems/money/money/view_table/view_table_sheet.h"

enum {
    MEAS_FIRST = 20819,
    MEAS_SINCE = 20800,
    MEAS_NIGHTS = 12,
    MEAS_LINES = 5,
    MEAS_BILLS = 8,
    MEAS_ROW_COLS = 7,
    MEAS_ROW_ROOM = 840,
    MEAS_ROW_GAP = 8,
    MEAS_FIELD_FLOOR = 96,
    MEAS_FIELD_ALL = 31,
    MEAS_FIELD_MIXED = 21,
    MEAS_ARENA_BYTES = 524288,
    MEAS_JSON_BYTES = 131072,
    MEAS_EVENING_S = 36000,
    MEAS_LENGTH_S = 21600,
    MEAS_OFFSET_S = 7200
};

typedef struct meas_totals {
    uint64_t parts;
    uint64_t payload;
    uint64_t drawn;
    uint64_t values;
    uint64_t bytes;
    uint64_t message;
    uint32_t nights_reply;
    uint32_t head_reply;
    uint32_t sugs_reply;
    uint32_t bills_reply;
} meas_totals;

static costs_book meas_book;
static money_venue_venue meas_venue;
static money_sales_shared_sales meas_sales;
static costs_month meas_month;
static costs_gaps meas_gaps;
static view_table_scratch meas_scratch;
static unsigned char meas_reply[ROWS_TAIL_MAX];
static unsigned char meas_arena_bytes[MEAS_ARENA_BYTES];
static char meas_json[MEAS_JSON_BYTES];

static void meas_add_line(const char *name, uint8_t how, bool estimated, bool with_rate) {
    costs_line *line = &meas_book.line[meas_book.n_lines++];
    meas_book.last_fact++;
    line->fact = meas_book.last_fact;
    line->added_day = MEAS_SINCE;
    line->how = how;
    line->result = MONEY_COSTS_IS_COST;
    line->name_bytes = (uint16_t)strlen(name);
    memcpy(line->name, name, line->name_bytes);
    if (!with_rate) return;
    money_costs_rate_set *rate = &meas_book.rate[meas_book.n_rates++].said;
    meas_book.last_fact++;
    rate->fact = meas_book.last_fact;
    rate->line = meas_book.n_lines;
    rate->since_day = how == MONEY_COSTS_PER_MONTH ? MEAS_SINCE : MEAS_FIRST + MEAS_NIGHTS;
    rate->amount_days = MONEY_COSTS_WEEKDAYS_ALL;
    rate->state = MONEY_COSTS_RATE_IS_SET;
    rate->estimated = estimated ? 1u : 0u;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) rate->amounts[day] = 2000;
}

static void meas_add_usual(uint32_t line) {
    money_costs_usual_set *usual = &meas_book.usual[meas_book.n_usual++];
    meas_book.last_fact++;
    usual->fact = meas_book.last_fact;
    usual->line = line;
    usual->since_day = MEAS_FIRST + MEAS_NIGHTS;
    usual->number = 8u;
    usual->days = MONEY_COSTS_WEEKDAYS_ALL;
    usual->state = MONEY_COSTS_USUAL_IS_SET;
}

static void meas_add_event(uint32_t offset) {
    money_venue_event *event = &meas_venue.calendar.events[meas_venue.calendar.n_events++];
    int64_t start = eutime_night_start_utc(MEAS_FIRST + (int32_t)offset, MONEY_VENUE_UTC_OFFSET_S) + MEAS_EVENING_S;
    event->used = 1u;
    event->core.brand = 1u;
    event->core.start_utc = start;
    event->core.end_utc = start + MEAS_LENGTH_S;
    memset(event->core.event_id, (unsigned char)(offset + 1u), MONEY_VENUE_ID_BYTES);
    event->series[0] = 1u;
    memcpy(event->name, "Club Night", 10u);
    money_sales_shared_night *night = &meas_sales.nights[meas_sales.n_nights++];
    night->night = MEAS_FIRST + (int32_t)offset;
    night->source = MONEY_SOURCE_TOTALS;
    night->bar_cents = 119000;
}

static void meas_add_lines(void) {
    char label[24];
    for (uint32_t col = 0; col < MEAS_LINES; col++) {
        (void)snprintf(label, sizeof label, "Line %u", col + 1u);
        meas_add_line(label, MONEY_COSTS_PER_HOUR, false, true);
        meas_add_usual(meas_book.n_lines);
    }
    for (uint32_t bill = 0; bill < MEAS_BILLS; bill++) {
        (void)snprintf(label, sizeof label, "Bill %u", bill + 1u);
        meas_add_line(label, MONEY_COSTS_PER_MONTH, (bill % 2u) == 0u, (bill % 2u) == 0u);
    }
}

static void meas_setup_month(void) {
    memset(&meas_book, 0, sizeof meas_book);
    memset(&meas_venue, 0, sizeof meas_venue);
    memset(&meas_sales, 0, sizeof meas_sales);
    meas_book.income[meas_book.n_income++] = (money_costs_income_vat_set){
        .fact = ++meas_book.last_fact, .since_day = MEAS_SINCE, .bar_vat = 1900u, .door_vat = 700u,
        .said = MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR, .state = MONEY_COSTS_INCOME_VAT_IS_SET};
    meas_add_lines();
    for (uint32_t offset = 0; offset < MEAS_NIGHTS; offset++) meas_add_event(offset);
    costs_month_input input = {.book = &meas_book, .venue = &meas_venue, .sales = &meas_sales,
                               .first = MEAS_FIRST, .tonight = MEAS_FIRST + MEAS_NIGHTS};
    costs_month_reckon(&input, &meas_scratch.month_work, &meas_month);
    costs_gaps_find(&input, &meas_scratch.month_work, &meas_gaps);
}

static core_str_t meas_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool meas_write_rows(rows_data *data, const rows_words *words, core_buf_t *out) {
    rows_place row = {0};
    json_writer_t writer;
    uint32_t count = 0;
    while (rows_data_next(data, &row)) {
        if (count++ > 0u) core_buf_put_char(out, ',');
        if (!json_w_init(&writer, out) || !rows_data_write(data, row, words, &writer) || !json_w_done(&writer)) return false;
    }
    return true;
}

typedef struct meas_part_spec {
    const char *name;
    const rows_table *table;
    uint32_t part;
    uint32_t *reply_bytes;
} meas_part_spec;

__attribute__((noinline)) static bool meas_append_part(const meas_part_spec *spec, core_buf_t *out) {
    static face_words told = {.base_offset_s = MEAS_OFFSET_S};
    const rows_words words = {.place = meas_json, .capacity = sizeof meas_json - 1u, .shown = meas_shown,
                              .context = &told, .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    costs_month_input input = {.book = &meas_book, .venue = &meas_venue, .sales = &meas_sales,
                               .first = MEAS_FIRST, .tonight = MEAS_FIRST + MEAS_NIGHTS};
    view_table_sheet_read read = {.input = &input, .month = &meas_month, .gaps = &meas_gaps, .scratch = &meas_scratch, .part = spec->part};
    rows_data data;
    if (!view_table_sheet_collect(&read, meas_reply, sizeof meas_reply, spec->reply_bytes)) return false;
    if (!rows_data_open(&data, meas_reply, *spec->reply_bytes, spec->table)) return false;
    core_buf_put_str(out, core_str_from_cstr("\""));
    core_buf_put_str(out, core_str_from_cstr(spec->name));
    core_buf_put_str(out, core_str_from_cstr("\":{\"rows\":["));
    if (!meas_write_rows(&data, &words, out)) return false;
    core_buf_put_str(out, core_str_from_cstr("]}"));
    return !core_buf_overflow(out);
}

static bool meas_payload_of_table(const rows_table *table, uint32_t rows_most, uint64_t *bytes) {
    uint64_t shown[2] = {0, 0};
    for (uint32_t index = 0; index < table->column_count && index < 128u; index++) {
        if (table->columns[index].shape != table->shape) continue;
        if (strncmp(table->columns[index].name, "missing_", 8u) == 0 && table->shape == 2u) continue;
        shown[index / 64u] |= UINT64_C(1) << (index % 64u);
    }
    *bytes = screendoc_row_payload_bytes(table, shown, 2u, rows_most);
    return *bytes > SCREENDOC_PAYLOAD_ENVELOPE;
}

static uint64_t meas_count_drawn(void) {
    uint64_t chrome = 1u + 1u + 1u + 1u + 1u + 1u + 1u + 2u;
    uint64_t suggestions = 1u + MEAS_LINES * 4u;
    uint64_t head = 1u + 2u + 1u + 1u + MEAS_LINES * 3u;
    uint64_t nights = MEAS_NIGHTS * (1u + 1u + 1u + MEAS_LINES * 4u);
    uint64_t bills = MEAS_BILLS * 1u + MEAS_BILLS * 1u + 12u + 12u + 16u + MEAS_BILLS * 5u;
    return chrome + suggestions + head + nights + bills;
}

static bool meas_count_missing_cells(const json_value_t *nights, uint32_t *cells) {
    char key[16];
    *cells = 0u;
    for (size_t row = 0; row < json_len(nights); row++) {
        for (uint32_t col = 0; col < MEAS_LINES; col++) {
            bool missing = false;
            (void)snprintf(key, sizeof key, "missing_%u", col + 1u);
            if (!json_get_bool(json_obj_get(json_at(nights, row), core_str_from_cstr(key)), &missing)) return false;
            if (missing) (*cells)++;
        }
    }
    return true;
}

static bool meas_fill_payload(meas_totals *out) {
    uint64_t p_nights = 0;
    uint64_t p_head = 0;
    uint64_t p_bills = 0;
    if (!meas_payload_of_table(&view_table_nights_table, MEAS_NIGHTS, &p_nights)) return false;
    if (!meas_payload_of_table(&view_table_head_table, 1u, &p_head)) return false;
    if (!meas_payload_of_table(&view_table_bills_table, MEAS_BILLS, &p_bills)) return false;
    out->payload = SCREENDOC_PAYLOAD_ENVELOPE + (p_nights - SCREENDOC_PAYLOAD_ENVELOPE) +
                   (p_head - SCREENDOC_PAYLOAD_ENVELOPE) + (p_bills - SCREENDOC_PAYLOAD_ENVELOPE);
    printf("measure payload_parts nights=%llu head=%llu bills=%llu\n",
           (unsigned long long)(p_nights - SCREENDOC_PAYLOAD_ENVELOPE),
           (unsigned long long)(p_head - SCREENDOC_PAYLOAD_ENVELOPE),
           (unsigned long long)(p_bills - SCREENDOC_PAYLOAD_ENVELOPE));
    return true;
}

static void meas_print_totals(const meas_totals *out) {
    printf("measure parts=%llu/%u values=%llu/%u drawn=%llu/%u bytes=%llu/%u payload=%llu/%u message=%llu/%u "
           "replies=%u,%u,%u,%u\n",
           (unsigned long long)out->parts, (unsigned)SCREENDOC_PARTS_MAX,
           (unsigned long long)out->values, (unsigned)SCREENFRAME_ROOM_VALUES,
           (unsigned long long)out->drawn, (unsigned)SCREENFRAME_ROOM_DRAWN,
           (unsigned long long)out->bytes, (unsigned)SCREENFRAME_ROOM_BYTES,
           (unsigned long long)out->payload, (unsigned)SCREENDOC_PAYLOAD_MAX,
           (unsigned long long)out->message, (unsigned)SCREENFRAME_ROOM_MESSAGE,
           out->nights_reply, out->head_reply, out->sugs_reply, out->bills_reply);
}

__attribute__((noinline)) static bool meas_build_data(core_buf_t *buf, meas_totals *out) {
    const meas_part_spec specs[4] = {
        {.name = "nights", .table = &view_table_nights_table, .part = VIEW_TABLE_PART_NIGHTS, .reply_bytes = &out->nights_reply},
        {.name = "head", .table = &view_table_head_table, .part = VIEW_TABLE_PART_HEAD, .reply_bytes = &out->head_reply},
        {.name = "sugs", .table = &view_table_sugs_table, .part = VIEW_TABLE_PART_SUGS, .reply_bytes = &out->sugs_reply},
        {.name = "bills", .table = &view_table_bills_table, .part = VIEW_TABLE_PART_BILLS, .reply_bytes = &out->bills_reply}};
    CORE_BUF_START(buf, meas_json);
    core_buf_put_char(buf, '{');
    for (size_t index = 0u; index < 4u; index++) {
        if (index > 0u) core_buf_put_char(buf, ',');
        if (!meas_append_part(&specs[index], buf)) return false;
    }
    core_buf_put_char(buf, '}');
    return !core_buf_overflow(buf);
}

static bool meas_finish(const json_value_t *data, size_t block_len, meas_totals *out, ctest_t *test) {
    screenweight_bulk bulk = {0};
    uint32_t missing_cells = 0u;
    const json_value_t *nights = json_obj_get(json_obj_get(data, core_str_from_cstr("nights")), core_str_from_cstr("rows"));
    CHECK(test, meas_count_missing_cells(nights, &missing_cells));
    printf("measure missing_cells=%u/%u\n", missing_cells, MEAS_NIGHTS * MEAS_LINES);
    CHECK_EQ_U64(test, missing_cells, MEAS_NIGHTS * MEAS_LINES);
    if (!screenweight_bulk_of(&bulk, data) || !meas_fill_payload(out)) return false;
    out->values = bulk.values;
    out->bytes = bulk.bytes;
    out->message = bulk.written + block_len;
    out->drawn = meas_count_drawn();
    meas_print_totals(out);
    return true;
}

__attribute__((noinline)) static bool meas_collect_all(ctest_t *test, meas_totals *out) {
    core_str_t block = {0};
    core_arena_t arena;
    core_buf_t buf;
    const json_value_t *doc = NULL;
    const json_value_t *data = NULL;
    json_limits_t limits = {.max_depth = 16, .max_input = MEAS_JSON_BYTES, .max_string = 1024, .max_elements = 16384};
    memset(out, 0, sizeof *out);
    if (!clubd_screens_standard(SCREENBOOK_BLOCK, core_str_from_cstr("gap_table"), &block)) return false;
    CORE_ARENA_START(&arena, meas_arena_bytes);
    if (json_parse(&arena, block, NULL, (json_output_t){&doc, NULL}) != JSON_OK) return false;
    out->parts = json_len(json_obj_get(doc, core_str_from_cstr("document")));
    if (!meas_build_data(&buf, out)) return false;
    if (json_parse(&arena, core_buf_str(&buf), &limits, (json_output_t){&data, NULL}) != JSON_OK) return false;
    return meas_finish(data, block.len, out, test);
}

static void meas_check_replies_fit(ctest_t *test, const meas_totals *totals) {
    CHECK(test, totals->nights_reply <= ROWS_TAIL_MAX);
    CHECK(test, totals->head_reply <= ROWS_TAIL_MAX);
    CHECK(test, totals->sugs_reply <= ROWS_TAIL_MAX);
    CHECK(test, totals->bills_reply <= ROWS_TAIL_MAX);
}

static void t_measure_gap_table_twenty_by_six_and_eight_bills(ctest_t *test) {
    meas_totals totals;
    meas_setup_month();
    CHECK(test, meas_collect_all(test, &totals));
    CHECK(test, totals.parts <= SCREENDOC_PARTS_MAX);
    CHECK(test, totals.values <= SCREENFRAME_ROOM_VALUES);
    CHECK(test, totals.drawn <= SCREENFRAME_ROOM_DRAWN);
    CHECK(test, totals.bytes <= SCREENFRAME_ROOM_BYTES);
    CHECK(test, totals.payload <= SCREENDOC_PAYLOAD_MAX);
    CHECK(test, totals.message <= SCREENFRAME_ROOM_MESSAGE);
    meas_check_replies_fit(test, &totals);
}

static const json_value_t *meas_find_part(const json_value_t *parts, core_str_t wanted) {
    for (size_t idx = 0u; idx < json_len(parts); idx++) {
        const json_value_t *part = json_at(parts, idx);
        core_str_t identity = {0};
        if (json_get_str(json_obj_get(part, core_str_from_cstr("id")), &identity) && core_str_eq(identity, wanted)) return part;
    }
    return NULL;
}

static bool meas_row_weights(const json_value_t *doc, const char *row_id, uint32_t out[MEAS_ROW_COLS]) {
    const json_value_t *parts = json_obj_get(doc, core_str_from_cstr("document"));
    const json_value_t *children = json_obj_get(meas_find_part(parts, core_str_from_cstr(row_id)), core_str_from_cstr("children"));
    if (json_len(children) != MEAS_ROW_COLS) return false;
    for (uint32_t col = 0u; col < MEAS_ROW_COLS; col++) {
        core_str_t child_id = {0};
        int64_t weight = 0;
        if (!json_get_str(json_at(children, col), &child_id)) return false;
        const json_value_t *child = meas_find_part(parts, child_id);
        if (!json_get_i64(json_obj_get(child, core_str_from_cstr("weight")), &weight) || weight <= 0) return false;
        out[col] = (uint32_t)weight;
    }
    return true;
}

static bool meas_pin_floors(const uint32_t weights[MEAS_ROW_COLS], const uint32_t floors[MEAS_ROW_COLS], bool pinned[MEAS_ROW_COLS],
                            uint32_t out[MEAS_ROW_COLS]) {
    uint32_t room = MEAS_ROW_ROOM - (MEAS_ROW_COLS - 1u) * MEAS_ROW_GAP;
    uint32_t sum = 0u;
    bool changed = false;
    for (uint32_t idx = 0u; idx < MEAS_ROW_COLS; idx++) {
        if (pinned[idx]) room -= floors[idx];
        else sum += weights[idx];
    }
    for (uint32_t idx = 0u; idx < MEAS_ROW_COLS && sum > 0u; idx++) {
        if (!pinned[idx] && (room * weights[idx]) / sum < floors[idx]) {
            pinned[idx] = true;
            out[idx] = floors[idx];
            changed = true;
        }
    }
    return changed;
}

static void meas_compute_widths(const uint32_t weights[MEAS_ROW_COLS], uint32_t field_mask, uint32_t out[MEAS_ROW_COLS]) {
    uint32_t floors[MEAS_ROW_COLS] = {0};
    bool pinned[MEAS_ROW_COLS] = {false};
    for (uint32_t col = 0u; col < MEAS_LINES; col++) {
        if (((field_mask >> col) & 1u) != 0u) floors[2u + col] = MEAS_FIELD_FLOOR;
    }
    while (meas_pin_floors(weights, floors, pinned, out)) {}
    uint32_t room = MEAS_ROW_ROOM - (MEAS_ROW_COLS - 1u) * MEAS_ROW_GAP;
    uint32_t sum = 0u;
    for (uint32_t idx = 0u; idx < MEAS_ROW_COLS; idx++) {
        if (pinned[idx]) room -= floors[idx];
        else sum += weights[idx];
    }
    for (uint32_t idx = 0u; idx < MEAS_ROW_COLS && sum > 0u; idx++) {
        if (!pinned[idx]) out[idx] = (room * weights[idx]) / sum;
    }
}

static void t_measure_row_column_widths_match(ctest_t *test) {
    core_str_t block = {0};
    core_arena_t arena;
    const json_value_t *doc = NULL;
    uint32_t head_weights[MEAS_ROW_COLS] = {0};
    uint32_t night_weights[MEAS_ROW_COLS] = {0};
    uint32_t head_widths[MEAS_ROW_COLS] = {0};
    uint32_t fields_widths[MEAS_ROW_COLS] = {0};
    uint32_t amounts_widths[MEAS_ROW_COLS] = {0};
    uint32_t mixed_widths[MEAS_ROW_COLS] = {0};
    CHECK(test, clubd_screens_standard(SCREENBOOK_BLOCK, core_str_from_cstr("gap_table"), &block));
    CORE_ARENA_START(&arena, meas_arena_bytes);
    CHECK(test, json_parse(&arena, block, NULL, (json_output_t){&doc, NULL}) == JSON_OK);
    CHECK(test, meas_row_weights(doc, "head_row", head_weights) && meas_row_weights(doc, "night_row", night_weights));
    meas_compute_widths(head_weights, 0u, head_widths);
    meas_compute_widths(night_weights, MEAS_FIELD_ALL, fields_widths);
    meas_compute_widths(night_weights, 0u, amounts_widths);
    meas_compute_widths(night_weights, MEAS_FIELD_MIXED, mixed_widths);
    for (uint32_t col = 0u; col < MEAS_ROW_COLS; col++) {
        CHECK_EQ_U64(test, head_widths[col], fields_widths[col]);
        CHECK_EQ_U64(test, head_widths[col], amounts_widths[col]);
        CHECK_EQ_U64(test, head_widths[col], mixed_widths[col]);
    }
    CHECK(test, head_widths[0] == 198u && head_widths[1] == 99u);
}

CTEST_SUITE("face_gap_table_measure",
            {"measure_gap_table_twenty_by_six_and_eight_bills", t_measure_gap_table_twenty_by_six_and_eight_bills},
            {"measure_row_column_widths_match", t_measure_row_column_widths_match})
