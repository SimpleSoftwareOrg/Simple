#include "systems/money/money/ask_money/tests/ask_money_table_books_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/hash.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/str.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/money/money/ask_money/ask_money.h"

costs_book table_book;
money_venue_venue table_venue;
money_sales_shared_sales table_sales;
costs_month table_month;
costs_gaps table_gaps;
ask_money_sheet_table_plan table_cols;

static view_table_scratch table_scratch;
static unsigned char table_reply[ROWS_TAIL_MAX];
static char table_json[TABLE_JSON_BYTES];
static char table_cols_text[ASK_MONEY_TEXT_BYTES + 1];
static rows_data table_data;
static rows_place table_row;
static uint32_t table_nightly[9];
static uint32_t table_bills[13];

uint64_t table_rand(uint64_t *state) {
    *state += UINT64_C(0x9E3779B97F4A7C15);
    return core_mix64(*state);
}

static uint32_t table_rand_u32(uint64_t *rng, uint32_t limit) {
    return core_at_most_u32(table_rand(rng) % limit, limit);
}

static int32_t table_rand_i32(uint64_t *rng, uint32_t limit) {
    return core_clamp_i32(table_rand_u32(rng, limit));
}

static void table_id(uint8_t out[MONEY_COSTS_ID_BYTES], uint8_t tag) {
    memset(out, 0, MONEY_COSTS_ID_BYTES);
    out[0] = 0x55u;
    out[MONEY_COSTS_ID_BYTES - 1u] = tag;
}

static uint32_t table_add_line(char prefix, uint32_t num, uint8_t how, uint8_t res) {
    costs_line *line = &table_book.line[table_book.n_lines++];
    core_buf_t name_buf;
    table_book.last_fact++;
    line->fact = table_book.last_fact;
    line->how = how;
    line->result = res;
    line->added_day = TABLE_JUNE;
    CORE_BUF_START(&name_buf, line->name);
    core_buf_put_char(&name_buf, prefix);
    core_buf_put_u64(&name_buf, num);
    line->name_bytes = core_at_most_u16(core_buf_len(&name_buf), MONEY_COSTS_NAME_MAX);
    return table_book.n_lines;
}

static void table_add_rate(uint64_t *rng, uint32_t line, int32_t since, bool est) {
    static const uint16_t vats[3] = {0u, 900u, 2000u};
    money_costs_rate_set *rate = &table_book.rate[table_book.n_rates++].said;
    int64_t cents = 1000 + (int64_t)(table_rand(rng) % 5000u);
    uint16_t vat = vats[table_rand_u32(rng, 3u)];
    uint8_t paid = core_at_most_u8(table_rand_u32(rng, 2u) + 1u, 2u);
    uint64_t series_roll = table_rand(rng) % 3u;
    table_book.last_fact++;
    *rate = (money_costs_rate_set){.fact = table_book.last_fact, .line = line, .since_day = since, .amount_days = MONEY_COSTS_WEEKDAYS_ALL,
                                   .vat = vat, .paid = paid, .state = MONEY_COSTS_RATE_IS_SET, .estimated = est ? 1u : 0u};
    if (series_roll == 0u) table_id(rate->series, core_at_most_u8(table_rand_u32(rng, 2u) + 1u, 2u));
    for (uint32_t weekday = 0u; weekday < MONEY_COSTS_WEEKDAYS; weekday++) rate->amounts[weekday] = cents;
}

static void table_add_usual(uint64_t *rng, uint32_t line) {
    money_costs_usual_set *usual = &table_book.usual[table_book.n_usual++];
    int32_t since = TABLE_JUNE + table_rand_i32(rng, 15u);
    uint32_t number = 4u * (1u + table_rand_u32(rng, 4u));
    table_book.last_fact++;
    *usual = (money_costs_usual_set){.fact = table_book.last_fact, .line = line, .since_day = since,
                                     .number = number, .days = MONEY_COSTS_WEEKDAYS_ALL,
                                     .state = MONEY_COSTS_USUAL_IS_SET};
}

static void table_add_event(uint8_t tag, int32_t day, uint8_t series) {
    money_venue_event *event = &table_venue.calendar.events[table_venue.calendar.n_events++];
    event->used = 1u;
    event->core.brand = 1u;
    event->core.start_utc = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + TABLE_EVENING_S + tag;
    event->core.end_utc = event->core.start_utc + TABLE_LENGTH_S;
    table_id(event->core.event_id, tag);
    if (series != 0u) table_id(event->series, series);
    memcpy(event->name, "Night", 5u);
}

static void table_add_entry(uint32_t line, int32_t day, uint64_t *rng) {
    money_costs_entry_set *said = &table_book.entry[table_book.n_entries++].said;
    table_book.last_fact++;
    *said = (money_costs_entry_set){.fact = table_book.last_fact, .line = line, .day = day,
                                    .amount_cents = 1500 + (int64_t)(table_rand(rng) % 8000u),
                                    .vat = (table_rand(rng) % 2u) == 0u ? 0u : 2000u, .paid = MONEY_COSTS_PAID_BANK,
                                    .state = MONEY_COSTS_ENTRY_REAL};
}

static uint8_t table_pick_result(uint64_t *rng) {
    return (table_rand(rng) % 10u) == 0u ? MONEY_COSTS_IS_INVESTMENT : MONEY_COSTS_IS_COST;
}

static void table_build_nightly_lines(uint64_t *rng, uint32_t nightly[9], uint32_t count) {
    static const uint8_t hows[5] = {MONEY_COSTS_PER_HOUR, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_PER_PERSON_NIGHT,
                                    MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_SHARE_OF_DOOR};
    nightly[0] = count;
    for (uint32_t idx = 0u; idx < count; idx++) {
        uint32_t how_idx = table_rand_u32(rng, 5u);
        uint8_t result = table_pick_result(rng);
        uint32_t line_id = table_add_line('N', idx + 1u, hows[how_idx], result);
        nightly[idx + 1u] = line_id;
        table_book.line[line_id - 1u].added_day = TABLE_JUNE + table_rand_i32(rng, 10u);
        uint32_t rates = table_rand_u32(rng, 3u);
        for (uint32_t step = 0u; step < rates; step++) {
            int32_t since = TABLE_JUNE + table_rand_i32(rng, 20u);
            table_add_rate(rng, line_id, since, false);
        }
        if ((table_rand(rng) % 2u) == 0u) table_add_usual(rng, line_id);
    }
}

static void table_build_bill_lines(uint64_t *rng, uint32_t bills[13], uint32_t count) {
    bills[0] = count;
    for (uint32_t idx = 0u; idx < count; idx++) {
        uint32_t line_id = table_add_line('B', idx + 1u, MONEY_COSTS_PER_MONTH, table_pick_result(rng));
        uint64_t roll = table_rand(rng) % 4u;
        bills[idx + 1u] = line_id;
        if (roll == 1u) table_add_rate(rng, line_id, TABLE_JUNE - 5, false);
        else if (roll == 2u) table_add_rate(rng, line_id, TABLE_JUNE - 5, true);
        else if (roll == 3u) table_add_rate(rng, line_id, TABLE_JUNE + 35, false);
    }
}

static void table_build_lines(uint64_t *rng, uint32_t nightly[9], uint32_t bills[13]) {
    uint32_t n_nightly = table_rand_u32(rng, 8u);
    uint32_t n_bills = table_rand_u32(rng, 12u);
    table_build_nightly_lines(rng, nightly, n_nightly);
    table_build_bill_lines(rng, bills, n_bills);
}

static void table_build_day_events(uint64_t *rng, int32_t day, uint8_t *tag) {
    uint32_t events = (table_rand(rng) % 5u) == 0u ? 2u : 1u;
    for (uint32_t event_idx = 0u; event_idx < events; event_idx++) {
        uint8_t series = core_at_most_u8(table_rand_u32(rng, 2u) + 1u, 2u);
        table_add_event(*tag, day, series);
        (*tag)++;
    }
    for (uint32_t idx = 0u; idx < table_nightly[0]; idx++) {
        uint32_t line_id = table_nightly[idx + 1u];
        if (table_book.line[line_id - 1u].how != MONEY_COSTS_PER_PERSON_EVENT && (table_rand(rng) % 4u) == 0u) {
            table_add_entry(line_id, day, rng);
        }
    }
}

void table_build_month(uint64_t seed) {
    uint64_t rng = seed;
    uint8_t tag = 1u;
    memset(&table_book, 0, sizeof table_book);
    memset(&table_venue, 0, sizeof table_venue);
    memset(&table_sales, 0, sizeof table_sales);
    table_build_lines(&rng, table_nightly, table_bills);
    uint32_t days = table_rand_u32(&rng, 18u);
    for (uint32_t off = 0u; off < days; off++) table_build_day_events(&rng, TABLE_JUNE + (int32_t)off, &tag);
    for (uint32_t idx = 0u; idx < table_bills[0]; idx++) {
        if ((table_rand(&rng) % 4u) == 0u) table_add_entry(table_bills[idx + 1u], TABLE_JUNE, &rng);
    }
}

void table_reckon(void) {
    costs_month_input input = {.book = &table_book, .venue = &table_venue, .sales = &table_sales,
                               .first = TABLE_JUNE, .tonight = TABLE_TONIGHT};
    costs_month_reckon(&input, &table_scratch.month_work, &table_month);
    costs_gaps_find(&input, &table_scratch.month_work, &table_gaps);
}

static core_str_t table_shown(void *context, uint8_t kind, core_str_t text) {
    return (context == NULL && kind == 255u) ? (core_str_t){0} : text;
}

static const rows_table *table_table_of(uint32_t part) {
    if (part == VIEW_TABLE_PART_HEAD) return &view_table_head_table;
    if (part == VIEW_TABLE_PART_BILLS) return &view_table_bills_table;
    if (part == VIEW_TABLE_PART_SUGS) return &view_table_sugs_table;
    return &view_table_nights_table;
}

static bool table_write_part_rows(uint32_t part, uint32_t bytes, const rows_words *words, core_buf_t *out) {
    json_writer_t writer;
    uint32_t count = 0u;
    if (bytes == 0u || !rows_data_open(&table_data, table_reply, bytes, table_table_of(part))) return true;
    memset(&table_row, 0, sizeof table_row);
    while (rows_data_next(&table_data, &table_row)) {
        if (count > 0u) core_buf_put_char(out, ',');
        count++;
        if (!json_w_init(&writer, out) || !rows_data_write(&table_data, table_row, words, &writer) || !json_w_done(&writer)) {
            return false;
        }
    }
    return true;
}

static const json_value_t *table_collect_part(uint32_t part, core_str_t after, core_arena_t *arena) {
    static face_words told = {.base_offset_s = TABLE_OFFSET_S};
    const rows_words words = {.place = table_json, .capacity = sizeof table_json - 1u, .shown = table_shown,
                              .context = &told, .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    costs_month_input input = {.book = &table_book, .venue = &table_venue, .sales = &table_sales,
                               .first = TABLE_JUNE, .tonight = TABLE_TONIGHT};
    view_table_sheet_read read = {.input = &input, .month = &table_month, .gaps = &table_gaps,
                                  .scratch = &table_scratch, .after = after, .part = part};
    uint32_t bytes = 0u;
    core_buf_t out;
    const json_value_t *root = NULL;
    json_limits_t limits = {.max_depth = 16, .max_input = TABLE_JSON_BYTES, .max_string = 1024, .max_elements = 16384};
    if (!view_table_sheet_collect(&read, table_reply, sizeof table_reply, &bytes) || !core_buf_init(&out, table_json, sizeof table_json - 1u)) {
        return NULL;
    }
    core_buf_put_char(&out, '[');
    if (!table_write_part_rows(part, bytes, &words, &out)) return NULL;
    core_buf_put_char(&out, ']');
    return (!core_buf_overflow(&out) && json_parse(arena, core_buf_str(&out), &limits, (json_output_t){&root, NULL}) == JSON_OK) ? root : NULL;
}

bool table_col_of(uint32_t line, uint32_t *col_out) {
    for (uint32_t col = 0u; col < table_cols.count; col++) {
        if (table_cols.line[col] == line) {
            *col_out = col;
            return true;
        }
    }
    return false;
}

static bool table_bill_visible(const json_value_t *bills, uint32_t line) {
    char wanted[16];
    core_str_t identity = {0};
    if (snprintf(wanted, sizeof wanted, "bill-%u", line) <= 0) return false;
    for (size_t idx = 0u; idx < json_len(bills); idx++) {
        const json_value_t *row = json_at(bills, idx);
        bool missing = false;
        if (json_get_str(json_obj_get(row, core_str_from_cstr("id")), &identity) && core_str_eq(identity, core_str_from_cstr(wanted))) {
            return json_get_bool(json_obj_get(row, core_str_from_cstr("missing")), &missing) && missing;
        }
    }
    return false;
}

static bool table_night_on_page(const json_value_t *nights, int32_t day, uint32_t col) {
    char wanted[16];
    char flag_key[16];
    core_str_t text = {0};
    bool missing = false;
    size_t len = words_date_text(day, wanted, sizeof wanted - 1u);
    if (len == 0u || snprintf(flag_key, sizeof flag_key, "missing_%u", col + 1u) <= 0) return false;
    wanted[len] = '\0';
    for (size_t idx = 0u; idx < json_len(nights); idx++) {
        const json_value_t *row = json_at(nights, idx);
        if (json_get_str(json_obj_get(row, core_str_from_cstr("day")), &text) && core_str_eq(text, core_str_from_cstr(wanted))) {
            return json_get_bool(json_obj_get(row, core_str_from_cstr(flag_key)), &missing) && missing;
        }
    }
    return false;
}

static bool table_night_on_any_page(const table_views *views, int32_t day, uint32_t col, core_arena_t *arena) {
    const json_value_t *page = views->nights;
    if (table_night_on_page(page, day, col)) return true;
    while (json_len(page) == VIEW_TABLE_NIGHTS_PAGE_MAX) {
        core_str_t last = {0};
        if (!json_get_str(json_obj_get(json_at(page, json_len(page) - 1u), core_str_from_cstr("id")), &last)) break;
        page = table_collect_part(VIEW_TABLE_PART_NIGHTS, last, arena);
        if (page == NULL || json_len(page) == 0u) break;
        if (table_night_on_page(page, day, col)) return true;
    }
    return false;
}

static bool table_gap_nights_visible(const table_views *views, uint32_t nights, uint32_t col, core_arena_t *arena) {
    for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if (((nights >> off) & 1u) != 0u && !table_night_on_any_page(views, TABLE_JUNE + (int32_t)off, col, arena)) {
            return false;
        }
    }
    return true;
}

bool table_check_gap_visible(const table_views *views, const costs_gap *gap, core_arena_t *arena) {
    int64_t left_out = 0;
    int64_t more_bills = 0;
    const json_value_t *head = json_at(views->head, 0u);
    if (head == NULL) return false;
    if (!json_get_i64(json_obj_get(head, core_str_from_cstr("left_out_count")), &left_out)) return false;
    if (!json_get_i64(json_obj_get(head, core_str_from_cstr("more_bills")), &more_bills)) return false;
    if (gap->kind == COSTS_GAP_BILL) return table_bill_visible(views->bills, gap->line[0]) || more_bills > 0;
    for (uint32_t slot = 0u; slot < gap->n_lines; slot++) {
        uint32_t col = 0u;
        if (!table_col_of(gap->line[slot], &col)) {
            if (left_out <= 0) return false;
            continue;
        }
        if (!table_gap_nights_visible(views, gap->nights, col, arena)) return false;
    }
    return true;
}

bool table_check_head_and_nights(const table_views *views) {
    core_str_t head_id = {0};
    core_str_t night_id = {0};
    if (json_len(views->head) != 1u) return false;
    if (!json_get_str(json_obj_get(json_at(views->head, 0u), core_str_from_cstr("id")), &head_id)) return false;
    if (!core_str_eq(head_id, core_str_from_cstr(table_cols.head_id))) return false;
    for (size_t idx = 0u; idx < json_len(views->nights); idx++) {
        if (!json_get_str(json_obj_get(json_at(views->nights, idx), core_str_from_cstr("id")), &night_id)) return false;
        if (night_id.len != head_id.len || memcmp(night_id.ptr + 10, head_id.ptr + 10, head_id.len - 10u) != 0) return false;
    }
    return true;
}

bool table_is_multi_event(uint32_t line, int32_t day) {
    if (line == 0u || line > table_book.n_lines || day < TABLE_JUNE) return false;
    return table_book.line[line - 1u].how == MONEY_COSTS_PER_PERSON_EVENT && table_cols.live_events[day - TABLE_JUNE] >= 2u;
}

bool table_gather_views(core_arena_t *arena, table_views *views) {
    core_buf_t text;
    CORE_BUF_START(&text, table_cols_text);
    ask_money_sheet_read sheet = {.book = &table_book, .venue = &table_venue, .sales = &table_sales,
                                  .arena = arena, .text = &text, .person = 1u, .today = TABLE_TONIGHT};
    if (!ask_money_sheet_table_columns(&sheet, TABLE_JUNE, &table_cols)) return false;
    views->head = table_collect_part(VIEW_TABLE_PART_HEAD, (core_str_t){0}, arena);
    views->nights = table_collect_part(VIEW_TABLE_PART_NIGHTS, (core_str_t){0}, arena);
    views->bills = table_collect_part(VIEW_TABLE_PART_BILLS, (core_str_t){0}, arena);
    views->sugs = table_collect_part(VIEW_TABLE_PART_SUGS, (core_str_t){0}, arena);
    return views->head != NULL && views->nights != NULL && views->bills != NULL && views->sugs != NULL;
}

static bool table_gap_multi_event_only(const costs_gap *gap) {
    for (uint32_t slot = 0u; slot < gap->n_lines; slot++) {
        for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
            if (((gap->nights >> off) & 1u) != 0u && !table_is_multi_event(gap->line[slot], TABLE_JUNE + (int32_t)off)) {
                return false;
            }
        }
    }
    return true;
}

bool table_only_multi_event_left(void) {
    for (uint32_t idx = 0u; idx < table_gaps.count; idx++) {
        const costs_gap *gap = &table_gaps.gap[idx];
        if (gap->kind == COSTS_GAP_BILL || !table_gap_multi_event_only(gap)) return false;
    }
    return true;
}
