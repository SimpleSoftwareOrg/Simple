#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/hash.h"
#include "lib/base/core/str.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/args/args.h"
#include "lib/view/face/face_words.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/ask_money/ask_money_sheet.h"
#include "systems/money/money/costs_fill/costs_fill.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"
#include "systems/money/money/view_table/view_table_sheet.h"

enum {
    TB_JUNE = 20605, TB_TONIGHT = 20637, TB_EVENING_S = 36000, TB_LENGTH_S = 10800,
    TB_JSON_BYTES = 131072, TB_ARENA_BYTES = 524288, TB_REQ_BYTES = 8192,
    TB_DRAIN_STEPS = 20, TB_OFFSET_S = 7200, TB_CENTS_EUR = 100
};

typedef struct tb_pick { uint32_t line; int32_t day; uint32_t value; uint16_t vat; bool is_bill; bool is_money; bool need_vat; } tb_pick;
typedef struct tb_views { const json_value_t *head; const json_value_t *nights; const json_value_t *bills; const json_value_t *sugs; } tb_views;
typedef struct tb_pick_ctx { uint64_t *rng; bool all_mode; bool want_vat; } tb_pick_ctx;

static costs_book tb_book; static money_venue_venue tb_venue; static money_sales_shared_sales tb_sales;
static costs_month tb_month; static costs_gaps tb_gaps; static view_table_scratch tb_scratch;
static costs_entry tb_before[COSTS_ENTRIES_CAP]; static costs_ask_plan tb_plan; static ask_money_sheet_table_plan tb_cols;
static money_venue_shifts_shift tb_shifts[MONEY_VENUE_PER_EVENT]; static unsigned char tb_reply[ROWS_TAIL_MAX];
static char tb_json[TB_JSON_BYTES]; static char tb_text[ASK_MONEY_TEXT_BYTES + 1];
static char tb_look[ASK_MONEY_TEXT_BYTES + 1]; static char tb_req[TB_REQ_BYTES];
static _Alignas(16) unsigned char tb_arena_buf[TB_ARENA_BYTES];
static tb_pick tb_picks[ASK_MONEY_SHEET_SAVE_MAX];
static rows_data tb_data; static rows_place tb_row; static args_reader tb_reader; static core_arena_t tb_arena;
static tb_views tb_cur_views; static ask_money_sheet_gap tb_looked; static uint32_t tb_nightly[9]; static uint32_t tb_bills[13];
static char tb_word_name[MONEY_COSTS_NAME_MAX + 1u]; static char tb_word_amt[32]; static char tb_word_vat[32];
static uint32_t tb_pick_count; static uint32_t tb_saved_total; static uint32_t tb_skipped_multi;

static uint64_t tb_rand(uint64_t *state) {
    *state += UINT64_C(0x9E3779B97F4A7C15);
    return core_mix64(*state);
}

static void tb_id(uint8_t out[MONEY_COSTS_ID_BYTES], uint8_t tag) {
    memset(out, 0, MONEY_COSTS_ID_BYTES);
    out[0] = 0x55u;
    out[MONEY_COSTS_ID_BYTES - 1u] = tag;
}

static uint32_t tb_add_line(char prefix, uint32_t num, uint8_t how, uint8_t res) {
    costs_line *line = &tb_book.line[tb_book.n_lines++];
    int wrote = snprintf(line->name, sizeof line->name, "%c%u", prefix, num);
    tb_book.last_fact++;
    line->fact = tb_book.last_fact;
    line->how = how;
    line->result = res;
    line->added_day = TB_JUNE;
    line->name_bytes = wrote > 0 ? (uint16_t)wrote : 0u;
    return tb_book.n_lines;
}

static void tb_add_rate(uint64_t *rng, uint32_t line, int32_t since, bool est) {
    static const uint16_t vats[3] = {0u, 900u, 2000u};
    money_costs_rate_set *rate = &tb_book.rate[tb_book.n_rates++].said;
    int64_t cents = 1000 + (int64_t)(tb_rand(rng) % 5000u);
    tb_book.last_fact++;
    *rate = (money_costs_rate_set){.fact = tb_book.last_fact, .line = line, .since_day = since, .amount_days = MONEY_COSTS_WEEKDAYS_ALL,
                                   .vat = vats[tb_rand(rng) % 3u], .paid = (uint8_t)(1u + (tb_rand(rng) % 2u)),
                                   .state = MONEY_COSTS_RATE_IS_SET, .estimated = est ? 1u : 0u};
    if (tb_rand(rng) % 3u == 0u) tb_id(rate->series, (uint8_t)(1u + (tb_rand(rng) % 2u)));
    for (uint32_t weekday = 0u; weekday < MONEY_COSTS_WEEKDAYS; weekday++) rate->amounts[weekday] = cents;
}

static void tb_add_usual(uint64_t *rng, uint32_t line) {
    money_costs_usual_set *usual = &tb_book.usual[tb_book.n_usual++];
    tb_book.last_fact++;
    *usual = (money_costs_usual_set){.fact = tb_book.last_fact, .line = line, .since_day = TB_JUNE + (int32_t)(tb_rand(rng) % 15u),
                                     .number = 4u * (1u + (uint32_t)(tb_rand(rng) % 4u)), .days = MONEY_COSTS_WEEKDAYS_ALL,
                                     .state = MONEY_COSTS_USUAL_IS_SET};
}

static void tb_add_event(uint8_t tag, int32_t day, uint8_t series) {
    money_venue_event *event = &tb_venue.calendar.events[tb_venue.calendar.n_events++];
    event->used = 1u;
    event->core.brand = 1u;
    event->core.start_utc = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + TB_EVENING_S + tag;
    event->core.end_utc = event->core.start_utc + TB_LENGTH_S;
    tb_id(event->core.event_id, tag);
    if (series != 0u) tb_id(event->series, series);
    memcpy(event->name, "Night", 5u);
}

static void tb_add_entry(uint32_t line, int32_t day, uint64_t *rng) {
    money_costs_entry_set *said = &tb_book.entry[tb_book.n_entries++].said;
    tb_book.last_fact++;
    *said = (money_costs_entry_set){.fact = tb_book.last_fact, .line = line, .day = day,
                                    .amount_cents = 1500 + (int64_t)(tb_rand(rng) % 8000u),
                                    .vat = (tb_rand(rng) % 2u) == 0u ? 0u : 2000u, .paid = MONEY_COSTS_PAID_BANK,
                                    .state = MONEY_COSTS_ENTRY_REAL};
}

static uint8_t tb_pick_result(uint64_t *rng) {
    return (tb_rand(rng) % 10u) == 0u ? MONEY_COSTS_IS_INVESTMENT : MONEY_COSTS_IS_COST;
}

static void tb_build_lines(uint64_t *rng, uint32_t nightly[8], uint32_t bills[13]) {
    static const uint8_t hows[5] = {MONEY_COSTS_PER_HOUR, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_PER_PERSON_NIGHT,
                                    MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_SHARE_OF_DOOR};
    uint32_t n_nightly = (uint32_t)(tb_rand(rng) % 8u);
    uint32_t n_bills = (uint32_t)(tb_rand(rng) % 12u);
    nightly[0] = n_nightly;
    for (uint32_t idx = 0u; idx < n_nightly; idx++) {
        uint32_t id = tb_add_line('N', idx + 1u, hows[tb_rand(rng) % 5u], tb_pick_result(rng));
        nightly[idx + 1u] = id;
        tb_book.line[id - 1u].added_day = TB_JUNE + (int32_t)(tb_rand(rng) % 10u);
        uint32_t rates = (uint32_t)(tb_rand(rng) % 3u);
        for (uint32_t step = 0u; step < rates; step++) tb_add_rate(rng, id, TB_JUNE + (int32_t)(tb_rand(rng) % 20u), false);
        if ((tb_rand(rng) % 2u) == 0u) tb_add_usual(rng, id);
    }
    bills[0] = n_bills;
    for (uint32_t idx = 0u; idx < n_bills; idx++) {
        uint32_t id = tb_add_line('B', idx + 1u, MONEY_COSTS_PER_MONTH, tb_pick_result(rng));
        uint64_t roll = tb_rand(rng) % 4u;
        bills[idx + 1u] = id;
        if (roll == 1u) tb_add_rate(rng, id, TB_JUNE - 5, false);
        else if (roll == 2u) tb_add_rate(rng, id, TB_JUNE - 5, true);
        else if (roll == 3u) tb_add_rate(rng, id, TB_JUNE + 35, false);
    }
}

static void tb_build_month(uint64_t seed) {
    uint64_t rng = seed;
    uint8_t tag = 1u;
    memset(&tb_book, 0, sizeof tb_book);
    memset(&tb_venue, 0, sizeof tb_venue);
    memset(&tb_sales, 0, sizeof tb_sales);
    tb_build_lines(&rng, tb_nightly, tb_bills);
    uint32_t days = (uint32_t)(tb_rand(&rng) % 18u);
    for (uint32_t off = 0u; off < days; off++) {
        int32_t day = TB_JUNE + (int32_t)off;
        uint32_t events = (tb_rand(&rng) % 5u) == 0u ? 2u : 1u;
        for (uint32_t ev = 0u; ev < events; ev++) tb_add_event(tag++, day, (uint8_t)(1u + (tb_rand(&rng) % 2u)));
        for (uint32_t idx = 0u; idx < tb_nightly[0]; idx++) {
            uint32_t id = tb_nightly[idx + 1u];
            if (tb_book.line[id - 1u].how != MONEY_COSTS_PER_PERSON_EVENT && (tb_rand(&rng) % 4u) == 0u) tb_add_entry(id, day, &rng);
        }
    }
    for (uint32_t idx = 0u; idx < tb_bills[0]; idx++) {
        if ((tb_rand(&rng) % 4u) == 0u) tb_add_entry(tb_bills[idx + 1u], TB_JUNE, &rng);
    }
}

static void tb_reckon(void) {
    costs_month_input input = {.book = &tb_book, .venue = &tb_venue, .sales = &tb_sales, .first = TB_JUNE, .tonight = TB_TONIGHT};
    costs_month_reckon(&input, &tb_scratch.month_work, &tb_month);
    costs_gaps_find(&input, &tb_scratch.month_work, &tb_gaps);
}

static core_str_t tb_shown(void *context, uint8_t kind, core_str_t text) {
    return (context == NULL && kind == 255u) ? (core_str_t){0} : text;
}

static const rows_table *tb_table_of(uint32_t part) {
    if (part == VIEW_TABLE_PART_HEAD) return &view_table_head_table;
    if (part == VIEW_TABLE_PART_BILLS) return &view_table_bills_table;
    if (part == VIEW_TABLE_PART_SUGS) return &view_table_sugs_table;
    return &view_table_nights_table;
}

static const json_value_t *tb_collect_part(uint32_t part, core_str_t after, core_arena_t *arena) {
    static face_words told = {.base_offset_s = TB_OFFSET_S};
    const rows_words words = {.place = tb_json, .capacity = sizeof tb_json - 1u, .shown = tb_shown,
                              .context = &told, .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    costs_month_input input = {.book = &tb_book, .venue = &tb_venue, .sales = &tb_sales, .first = TB_JUNE, .tonight = TB_TONIGHT};
    view_table_sheet_read read = {.input = &input, .month = &tb_month, .gaps = &tb_gaps, .scratch = &tb_scratch, .after = after, .part = part};
    uint32_t bytes = 0u;
    json_writer_t writer;
    core_buf_t out;
    const json_value_t *root = NULL;
    json_limits_t limits = {.max_depth = 16, .max_input = TB_JSON_BYTES, .max_string = 1024, .max_elements = 16384};
    if (!view_table_sheet_collect(&read, tb_reply, sizeof tb_reply, &bytes) || !core_buf_init(&out, tb_json, sizeof tb_json - 1u)) return NULL;
    core_buf_put_char(&out, '[');
    if (bytes > 0u && rows_data_open(&tb_data, tb_reply, bytes, tb_table_of(part))) {
        uint32_t count = 0u;
        memset(&tb_row, 0, sizeof tb_row);
        while (rows_data_next(&tb_data, &tb_row)) {
            if (count++ > 0u) core_buf_put_char(&out, ',');
            if (!json_w_init(&writer, &out) || !rows_data_write(&tb_data, tb_row, &words, &writer) || !json_w_done(&writer)) return NULL;
        }
    }
    core_buf_put_char(&out, ']');
    return (!core_buf_overflow(&out) && json_parse(arena, core_buf_str(&out), &limits, (json_output_t){&root, NULL}) == JSON_OK) ? root : NULL;
}

static bool tb_col_of(uint32_t line, uint32_t *col_out) {
    for (uint32_t col = 0u; col < tb_cols.count; col++) {
        if (tb_cols.line[col] == line) {
            *col_out = col;
            return true;
        }
    }
    return false;
}

static bool tb_bill_visible(const json_value_t *bills, uint32_t line) {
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

static bool tb_night_on_page(const json_value_t *nights, int32_t day, uint32_t col) {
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

static bool tb_night_on_any_page(const tb_views *views, int32_t day, uint32_t col, core_arena_t *arena) {
    const json_value_t *page = views->nights;
    if (tb_night_on_page(page, day, col)) return true;
    while (json_len(page) == VIEW_TABLE_NIGHTS_PAGE_MAX) {
        core_str_t last = {0};
        if (!json_get_str(json_obj_get(json_at(page, json_len(page) - 1u), core_str_from_cstr("id")), &last)) break;
        page = tb_collect_part(VIEW_TABLE_PART_NIGHTS, last, arena);
        if (page == NULL || json_len(page) == 0u) break;
        if (tb_night_on_page(page, day, col)) return true;
    }
    return false;
}

static bool tb_check_gap_visible(const tb_views *views, const costs_gap *gap, core_arena_t *arena) {
    int64_t left_out = 0;
    int64_t more_bills = 0;
    const json_value_t *head = json_at(views->head, 0u);
    if (head == NULL) return false;
    if (!json_get_i64(json_obj_get(head, core_str_from_cstr("left_out_count")), &left_out)) return false;
    if (!json_get_i64(json_obj_get(head, core_str_from_cstr("more_bills")), &more_bills)) return false;
    if (gap->kind == COSTS_GAP_BILL) return tb_bill_visible(views->bills, gap->line[0]) || more_bills > 0;
    for (uint32_t slot = 0u; slot < gap->n_lines; slot++) {
        uint32_t col = 0u;
        if (!tb_col_of(gap->line[slot], &col)) {
            if (left_out <= 0) return false;
            continue;
        }
        for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
            if (((gap->nights >> off) & 1u) != 0u && !tb_night_on_any_page(views, TB_JUNE + (int32_t)off, col, arena)) return false;
        }
    }
    return true;
}

static bool tb_check_head_and_nights(const tb_views *views) {
    core_str_t head_id = {0};
    core_str_t night_id = {0};
    if (json_len(views->head) != 1u) return false;
    if (!json_get_str(json_obj_get(json_at(views->head, 0u), core_str_from_cstr("id")), &head_id)) return false;
    if (!core_str_eq(head_id, core_str_from_cstr(tb_cols.head_id))) return false;
    for (size_t idx = 0u; idx < json_len(views->nights); idx++) {
        if (!json_get_str(json_obj_get(json_at(views->nights, idx), core_str_from_cstr("id")), &night_id)) return false;
        if (night_id.len != head_id.len || memcmp(night_id.ptr + 10, head_id.ptr + 10, head_id.len - 10u) != 0) return false;
    }
    return true;
}

static bool tb_is_multi_event(uint32_t line, int32_t day) {
    if (line == 0u || line > tb_book.n_lines || day < TB_JUNE) return false;
    return tb_book.line[line - 1u].how == MONEY_COSTS_PER_PERSON_EVENT && tb_cols.live_events[day - TB_JUNE] >= 2u;
}

static void tb_try_pick(uint32_t line, int32_t day, bool is_bill, tb_pick_ctx *ctx) {
    ask_money_sheet_read sheet = {.book = &tb_book, .venue = &tb_venue, .sales = &tb_sales, .today = TB_TONIGHT};
    uint16_t known_vat = 0u;
    uint32_t col = 0u;
    if (tb_pick_count >= ASK_MONEY_SHEET_SAVE_MAX) return;
    bool need_vat = !ask_money_sheet_line_vat(&sheet, line, day, &known_vat);
    if (need_vat != ctx->want_vat || (!ctx->all_mode && (tb_rand(ctx->rng) % 2u) == 0u)) return;
    bool is_money = is_bill || tb_book.line[line - 1u].how == MONEY_COSTS_SHARE_OF_DOOR;
    if (!is_bill && tb_col_of(line, &col)) is_money = strcmp(tb_cols.unit[col], "money") == 0;
    uint32_t val = is_bill ? (100u + (uint32_t)(tb_rand(ctx->rng) % 200u)) : (2u + (uint32_t)(tb_rand(ctx->rng) % 5u));
    tb_picks[tb_pick_count++] = (tb_pick){.line = line, .day = day, .value = val, .vat = need_vat ? 900u : known_vat,
                                          .is_bill = is_bill, .is_money = is_money, .need_vat = need_vat};
}

static void tb_pick_nights(const json_value_t *nights, tb_pick_ctx *ctx) {
    char flag_key[16];
    core_str_t text = {0};
    for (size_t row_idx = 0u; row_idx < json_len(nights); row_idx++) {
        const json_value_t *row = json_at(nights, row_idx);
        int32_t day = 0;
        if (!json_get_str(json_obj_get(row, core_str_from_cstr("day")), &text) || !eutime_day_from_text(text, &day)) continue;
        for (uint32_t col = 0u; col < tb_cols.count; col++) {
            bool missing = false;
            if (snprintf(flag_key, sizeof flag_key, "missing_%u", col + 1u) <= 0) continue;
            if (!json_get_bool(json_obj_get(row, core_str_from_cstr(flag_key)), &missing) || !missing) continue;
            if (tb_is_multi_event(tb_cols.line[col], day)) { tb_skipped_multi++; continue; }
            tb_try_pick(tb_cols.line[col], day, false, ctx);
        }
    }
}

static void tb_pick_bills(const json_value_t *bills, tb_pick_ctx *ctx) {
    core_str_t text = {0};
    for (size_t row_idx = 0u; row_idx < json_len(bills); row_idx++) {
        const json_value_t *row = json_at(bills, row_idx);
        bool missing = false;
        uint32_t line = 0u;
        if (!json_get_bool(json_obj_get(row, core_str_from_cstr("missing")), &missing) || !missing) continue;
        if (!json_get_str(json_obj_get(row, core_str_from_cstr("id")), &text) || text.len < 6u) continue;
        for (size_t pos = 5u; pos < text.len; pos++) line = line * 10u + (uint32_t)(text.ptr[pos] - '0');
        tb_try_pick(line, TB_JUNE, true, ctx);
    }
}

static bool tb_write_request(bool confirm, int64_t seen) {
    core_buf_t out;
    char date[WORDS_DATE_BYTES + 1u];
    CORE_BUF_START(&out, tb_req);
    core_buf_put_str(&out, core_str_from_cstr("{\"month\":\"2026-06\",\"rows\":["));
    for (uint32_t idx = 0u; idx < tb_pick_count; idx++) {
        const tb_pick *pick = &tb_picks[idx];
        const costs_line *said = &tb_book.line[pick->line - 1u];
        if (idx > 0u) core_buf_put_char(&out, ',');
        core_buf_put_str(&out, core_str_from_cstr("{\"line\":\""));
        core_buf_put(&out, said->name, said->name_bytes);
        if (!pick->is_bill) {
            size_t len = words_date_text(pick->day, date, WORDS_DATE_BYTES);
            if (len == 0u) return false;
            date[len] = '\0';
            core_buf_put_str(&out, core_str_from_cstr("\",\"date\":\""));
            core_buf_put_str(&out, core_str_from_cstr(date));
        }
        core_buf_put_str(&out, core_str_from_cstr(pick->is_money ? "\",\"amount\":" : "\",\"number\":"));
        core_buf_put_u64(&out, pick->value);
        core_buf_put_char(&out, '}');
    }
    core_buf_put_str(&out, tb_picks[0].need_vat ? core_str_from_cstr("],\"vat\":9") : core_str_from_cstr("]"));
    if (confirm) {
        core_buf_put_str(&out, core_str_from_cstr(",\"confirm\":true,\"seen\":"));
        core_buf_put_u64(&out, (uint64_t)seen);
    }
    core_buf_put_char(&out, '}');
    tb_req[core_buf_len(&out)] = '\0';
    return !core_buf_overflow(&out);
}

static bool tb_check_words_for_entry(const money_costs_entry_set *entry, const tb_pick *pick) {
    const costs_line *line = &tb_book.line[entry->line - 1u];
    int64_t cents = entry->amount_cents < 0 ? -entry->amount_cents : entry->amount_cents;
    memcpy(tb_word_name, line->name, line->name_bytes);
    tb_word_name[line->name_bytes] = '\0';
    if (snprintf(tb_word_amt, sizeof tb_word_amt, "%lld.%02lld EUR", (long long)(entry->amount_cents / TB_CENTS_EUR),
                 (long long)(cents % TB_CENTS_EUR)) <= 0) return false;
    if (snprintf(tb_word_vat, sizeof tb_word_vat, "VAT %u.%02u %%", entry->vat / TB_CENTS_EUR, entry->vat % TB_CENTS_EUR) <= 0) return false;
    if (strstr(tb_look, tb_word_name) == NULL || strstr(tb_look, tb_word_amt) == NULL || strstr(tb_look, tb_word_vat) == NULL) return false;
    if (pick->is_money && entry->amount_cents != (int64_t)pick->value * TB_CENTS_EUR) return false;
    if (line->how == MONEY_COSTS_PER_PERSON_EVENT) {
        costs_night_cursor cursor = {0};
        costs_night_event met = {0};
        if (strstr(tb_look, "event") == NULL || !costs_night_next_event(&tb_venue, entry->day, &cursor, &met)) return false;
        if (!costs_same_id(entry->event, met.held.identity)) return false;
    }
    return true;
}

static bool tb_commit_batch(ctest_t *test, core_arena_t *arena) {
    core_buf_t text;
    uint32_t old_count = tb_book.n_entries;
    if (old_count > 0u) memcpy(tb_before, tb_book.entry, old_count * sizeof tb_before[0]);
    if (!tb_write_request(false, 0)) return false;
    CORE_BUF_START(&text, tb_look);
    ask_money_sheet_read sheet = {.book = &tb_book, .venue = &tb_venue, .sales = &tb_sales, .arena = arena,
                                  .text = &text, .arguments = core_str_from_cstr(tb_req), .person = 1u, .today = TB_TONIGHT};
    if (ask_money_sheet_fill_costs(&sheet, &tb_looked) != ASK_MONEY_SHEET_STANDS) return false;
    tb_look[core_buf_len(&text)] = '\0';
    if (!tb_write_request(true, tb_looked.seen)) return false;
    CORE_BUF_START(&text, tb_text);
    if (!args_open(&tb_reader, arena, core_str_from_cstr(tb_req), &text)) return false;
    costs_ask_in input = {.reader = &tb_reader, .book = &tb_book, .venue = &tb_venue, .sales = &tb_sales,
                          .shifts = tb_shifts, .person = 1u, .today = TB_TONIGHT, .tool = MONEY_TOOL_FILL_COSTS};
    costs_fill_plan_tool(&input, &tb_plan);
    if (tb_plan.outcome != MONEY_OUTCOME_CHANGED || tb_plan.count != tb_pick_count || tb_book.n_entries + tb_plan.count > COSTS_ENTRIES_CAP) return false;
    for (uint32_t idx = 0u; idx < tb_plan.count; idx++) {
        const money_costs_entry_set *entry = &tb_plan.entries[idx];
        CHECK(test, entry->replaces == 0u && entry->line == tb_picks[idx].line && entry->day == tb_picks[idx].day);
        CHECK(test, entry->vat == tb_picks[idx].vat && tb_check_words_for_entry(entry, &tb_picks[idx]));
        tb_book.entry[tb_book.n_entries++].said = *entry;
    }
    if (old_count > 0u) CHECK(test, memcmp(tb_before, tb_book.entry, old_count * sizeof tb_before[0]) == 0);
    tb_saved_total += tb_plan.count;
    return true;
}

static bool tb_gather_views(core_arena_t *arena, tb_views *views) {
    core_buf_t text;
    CORE_BUF_START(&text, tb_text);
    ask_money_sheet_read sheet = {.book = &tb_book, .venue = &tb_venue, .sales = &tb_sales,
                                  .arena = arena, .text = &text, .person = 1u, .today = TB_TONIGHT};
    if (!ask_money_sheet_table_columns(&sheet, TB_JUNE, &tb_cols)) return false;
    views->head = tb_collect_part(VIEW_TABLE_PART_HEAD, (core_str_t){0}, arena);
    views->nights = tb_collect_part(VIEW_TABLE_PART_NIGHTS, (core_str_t){0}, arena);
    views->bills = tb_collect_part(VIEW_TABLE_PART_BILLS, (core_str_t){0}, arena);
    views->sugs = tb_collect_part(VIEW_TABLE_PART_SUGS, (core_str_t){0}, arena);
    return views->head != NULL && views->nights != NULL && views->bills != NULL && views->sugs != NULL;
}

static bool tb_only_multi_event_left(void) {
    for (uint32_t idx = 0u; idx < tb_gaps.count; idx++) {
        const costs_gap *gap = &tb_gaps.gap[idx];
        if (gap->kind == COSTS_GAP_BILL) return false;
        for (uint32_t slot = 0u; slot < gap->n_lines; slot++) {
            for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
                if (((gap->nights >> off) & 1u) != 0u && !tb_is_multi_event(gap->line[slot], TB_JUNE + (int32_t)off)) return false;
            }
        }
    }
    return true;
}

static void tb_check_seed(ctest_t *test, uint64_t seed) {
    uint64_t rng = seed + UINT64_C(0x13579BDF);
    tb_build_month(seed);
    for (uint32_t step = 0u; step < TB_DRAIN_STEPS; step++) {
        tb_reckon();
        CORE_ARENA_START(&tb_arena, tb_arena_buf);
        CHECK(test, tb_gather_views(&tb_arena, &tb_cur_views));
        CHECK(test, tb_check_head_and_nights(&tb_cur_views));
        for (uint32_t idx = 0u; idx < tb_gaps.count; idx++) CHECK(test, tb_check_gap_visible(&tb_cur_views, &tb_gaps.gap[idx], &tb_arena));
        tb_pick_count = 0u;
        tb_pick_ctx ctx = {.rng = &rng, .all_mode = step > 0u, .want_vat = (step & 1u) != 0u};
        tb_pick_nights(tb_cur_views.nights, &ctx);
        tb_pick_bills(tb_cur_views.bills, &ctx);
        if (tb_pick_count == 0u) {
            ctx.all_mode = true;
            tb_pick_nights(tb_cur_views.nights, &ctx);
            tb_pick_bills(tb_cur_views.bills, &ctx);
        }
        if (tb_pick_count == 0u) {
            ctx.want_vat = !ctx.want_vat;
            tb_pick_nights(tb_cur_views.nights, &ctx);
            tb_pick_bills(tb_cur_views.bills, &ctx);
        }
        if (tb_pick_count == 0u) break;
        CHECK(test, tb_commit_batch(test, &tb_arena));
    }
    tb_reckon();
    CHECK(test, tb_only_multi_event_left());
}

static void tb_run_range(ctest_t *test, uint64_t first, uint64_t last) {
    for (uint64_t seed = first; seed <= last; seed++) tb_check_seed(test, seed);
    CHECK(test, tb_saved_total > 0u && tb_skipped_multi > 0u);
}

static void t_table_books_1_to_500(ctest_t *test) { tb_run_range(test, 1u, 500u); }
static void t_table_books_501_to_1000(ctest_t *test) { tb_run_range(test, 501u, 1000u); }
static void t_table_books_1001_to_1500(ctest_t *test) { tb_run_range(test, 1001u, 1500u); }

CTEST_SUITE("ask_money_table_books",
            {"table_books_1_to_500", t_table_books_1_to_500},
            {"table_books_501_to_1000", t_table_books_501_to_1000},
            {"table_books_1001_to_1500", t_table_books_1001_to_1500})
