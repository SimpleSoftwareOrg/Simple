#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/args/args.h"
#include "lib/view/words/words.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/ask_money/ask_money_sheet.h"
#include "systems/money/money/ask_money/tests/ask_money_table_books_kit.h"
#include "systems/money/money/costs_fill/costs_fill.h"

typedef struct table_pick {
    uint32_t line;
    int32_t day;
    uint32_t value;
    uint16_t vat;
    bool is_bill;
    bool is_money;
    bool need_vat;
} table_pick;

typedef struct table_pick_ctx {
    uint64_t *rng;
    bool all_mode;
    bool want_vat;
} table_pick_ctx;

static costs_entry table_before[COSTS_ENTRIES_CAP];
static costs_ask_plan table_plan;
static money_venue_shifts_shift table_shifts[MONEY_VENUE_PER_EVENT];
static char table_text[ASK_MONEY_TEXT_BYTES + 1];
static char table_look[ASK_MONEY_TEXT_BYTES + 1];
static char table_req[TABLE_REQ_BYTES];
static _Alignas(16) unsigned char table_arena_buf[TABLE_ARENA_BYTES];
static table_pick table_picks[ASK_MONEY_SHEET_SAVE_MAX];
static args_reader table_reader;
static core_arena_t table_arena;
static _Alignas(16) unsigned char table_yes_buf[ASK_MONEY_ARENA_BYTES / 2];
static core_arena_t table_yes_arena;
static table_views table_cur_views;
static ask_money_sheet_gap table_looked;
static char table_word_name[MONEY_COSTS_NAME_MAX + 1u];
static char table_word_amt[32];
static char table_word_vat[32];
static uint32_t table_pick_count;
static uint32_t table_saved_total;
static uint32_t table_skipped_multi;

static void table_try_pick(uint32_t line, int32_t day, bool is_bill, table_pick_ctx *ctx) {
    ask_money_sheet_read sheet = {.book = &table_book, .venue = &table_venue, .sales = &table_sales, .today = TABLE_TONIGHT};
    uint16_t known_vat = 0u;
    uint32_t col = 0u;
    if (table_pick_count >= ASK_MONEY_SHEET_SAVE_MAX) return;
    bool need_vat = !ask_money_sheet_line_vat(&sheet, line, day, &known_vat);
    if (need_vat != ctx->want_vat || (!ctx->all_mode && (table_rand(ctx->rng) % 2u) == 0u)) return;
    bool is_money = is_bill || table_book.line[line - 1u].how == MONEY_COSTS_SHARE_OF_DOOR;
    if (!is_bill && table_col_of(line, &col)) is_money = strcmp(table_cols.unit[col], "money") == 0;
    uint32_t val = is_bill ? (100u + (uint32_t)(table_rand(ctx->rng) % 200u)) : (2u + (uint32_t)(table_rand(ctx->rng) % 5u));
    table_picks[table_pick_count++] = (table_pick){.line = line, .day = day, .value = val, .vat = need_vat ? 900u : known_vat,
                                                   .is_bill = is_bill, .is_money = is_money, .need_vat = need_vat};
}

static void table_pick_nights(const json_value_t *nights, table_pick_ctx *ctx) {
    char flag_key[16];
    core_str_t text = {0};
    for (size_t row_idx = 0u; row_idx < json_len(nights); row_idx++) {
        const json_value_t *row = json_at(nights, row_idx);
        int32_t day = 0;
        if (!json_get_str(json_obj_get(row, core_str_from_cstr("day")), &text) || !eutime_day_from_text(text, &day)) continue;
        for (uint32_t col = 0u; col < table_cols.count; col++) {
            bool missing = false;
            if (snprintf(flag_key, sizeof flag_key, "missing_%u", col + 1u) <= 0) continue;
            if (!json_get_bool(json_obj_get(row, core_str_from_cstr(flag_key)), &missing) || !missing) continue;
            if (table_is_multi_event(table_cols.line[col], day)) { table_skipped_multi++; continue; }
            table_try_pick(table_cols.line[col], day, false, ctx);
        }
    }
}

static void table_pick_bills(const json_value_t *bills, table_pick_ctx *ctx) {
    core_str_t text = {0};
    for (size_t row_idx = 0u; row_idx < json_len(bills); row_idx++) {
        const json_value_t *row = json_at(bills, row_idx);
        bool missing = false;
        uint32_t line = 0u;
        if (!json_get_bool(json_obj_get(row, core_str_from_cstr("missing")), &missing) || !missing) continue;
        if (!json_get_str(json_obj_get(row, core_str_from_cstr("id")), &text) || text.len < 6u) continue;
        for (size_t pos = 5u; pos < text.len; pos++) line = line * 10u + (uint32_t)(text.ptr[pos] - '0');
        table_try_pick(line, TABLE_JUNE, true, ctx);
    }
}

static bool table_write_pick_item(core_buf_t *out, uint32_t idx) {
    char date[WORDS_DATE_BYTES + 1u];
    const table_pick *pick = &table_picks[idx];
    const costs_line *said = &table_book.line[pick->line - 1u];
    if (idx > 0u) core_buf_put_char(out, ',');
    core_buf_put_str(out, core_str_from_cstr("{\"line\":\""));
    core_buf_put(out, said->name, said->name_bytes);
    if (!pick->is_bill) {
        size_t len = words_date_text(pick->day, date, WORDS_DATE_BYTES);
        if (len == 0u) return false;
        date[len] = '\0';
        core_buf_put_str(out, core_str_from_cstr("\",\"date\":\""));
        core_buf_put_str(out, core_str_from_cstr(date));
    }
    core_buf_put_str(out, core_str_from_cstr(pick->is_money ? "\",\"amount\":" : "\",\"number\":"));
    core_buf_put_u64(out, pick->value);
    core_buf_put_char(out, '}');
    return !core_buf_overflow(out);
}

static bool table_write_request(bool confirm, int64_t seen) {
    core_buf_t out;
    CORE_BUF_START(&out, table_req);
    core_buf_put_str(&out, core_str_from_cstr("{\"month\":\"2026-06\",\"rows\":["));
    for (uint32_t idx = 0u; idx < table_pick_count; idx++) {
        if (!table_write_pick_item(&out, idx)) return false;
    }
    core_buf_put_str(&out, table_picks[0].need_vat ? core_str_from_cstr("],\"vat\":9") : core_str_from_cstr("]"));
    if (confirm) {
        core_buf_put_str(&out, core_str_from_cstr(",\"confirm\":true,\"seen\":"));
        core_buf_put_u64(&out, (uint64_t)seen);
    }
    core_buf_put_char(&out, '}');
    table_req[core_buf_len(&out)] = '\0';
    return !core_buf_overflow(&out);
}

static bool table_format_entry_words(const money_costs_entry_set *entry) {
    const costs_line *line = &table_book.line[entry->line - 1u];
    int64_t cents = entry->amount_cents < 0 ? -entry->amount_cents : entry->amount_cents;
    memcpy(table_word_name, line->name, line->name_bytes);
    table_word_name[line->name_bytes] = '\0';
    if (snprintf(table_word_amt, sizeof table_word_amt, "%lld.%02lld EUR", (long long)(entry->amount_cents / TABLE_CENTS_EUR),
                 (long long)(cents % TABLE_CENTS_EUR)) <= 0) return false;
    if (snprintf(table_word_vat, sizeof table_word_vat, "VAT %u.%02u %%", entry->vat / TABLE_CENTS_EUR, entry->vat % TABLE_CENTS_EUR) <= 0) {
        return false;
    }
    return strstr(table_look, table_word_name) != NULL && strstr(table_look, table_word_amt) != NULL && strstr(table_look, table_word_vat) != NULL;
}

static bool table_check_event_words(const money_costs_entry_set *entry) {
    costs_night_cursor cursor = {0};
    costs_night_event met = {0};
    if (strstr(table_look, "event") == NULL || !costs_night_next_event(&table_venue, entry->day, &cursor, &met)) return false;
    return costs_same_id(entry->event, met.held.identity);
}

static bool table_check_words_for_entry(const money_costs_entry_set *entry, const table_pick *pick) {
    const costs_line *line = &table_book.line[entry->line - 1u];
    if (!table_format_entry_words(entry)) return false;
    if (pick->is_money && entry->amount_cents != (int64_t)pick->value * TABLE_CENTS_EUR) return false;
    if (line->how == MONEY_COSTS_PER_PERSON_EVENT) return table_check_event_words(entry);
    return true;
}

static bool table_look_batch(core_arena_t *arena) {
    core_buf_t text;
    if (!table_write_request(false, 0)) return false;
    CORE_BUF_START(&text, table_look);
    ask_money_sheet_read sheet = {.book = &table_book, .venue = &table_venue, .sales = &table_sales, .arena = arena,
                                  .text = &text, .arguments = core_str_from_cstr(table_req), .person = 1u, .today = TABLE_TONIGHT};
    if (ask_money_sheet_fill_costs(&sheet, &table_looked) != ASK_MONEY_SHEET_STANDS) return false;
    table_look[core_buf_len(&text)] = '\0';
    return true;
}

static bool table_plan_batch(void) {
    core_buf_t text;
    CORE_ARENA_START(&table_yes_arena, table_yes_buf);
    if (!table_write_request(true, table_looked.seen)) return false;
    CORE_BUF_START(&text, table_text);
    if (!args_open(&table_reader, &table_yes_arena, core_str_from_cstr(table_req), &text)) return false;
    costs_ask_in input = {.reader = &table_reader, .book = &table_book, .venue = &table_venue, .sales = &table_sales,
                          .shifts = table_shifts, .person = 1u, .today = TABLE_TONIGHT, .tool = MONEY_TOOL_FILL_COSTS};
    costs_fill_plan_tool(&input, &table_plan);
    return table_plan.outcome == MONEY_OUTCOME_CHANGED && table_plan.count == table_pick_count &&
           table_book.n_entries + table_plan.count <= COSTS_ENTRIES_CAP;
}

static void table_apply_batch(ctest_t *test, uint32_t old_count) {
    for (uint32_t idx = 0u; idx < table_plan.count; idx++) {
        const money_costs_entry_set *entry = &table_plan.entries[idx];
        CHECK(test, entry->replaces == 0u && entry->line == table_picks[idx].line && entry->day == table_picks[idx].day);
        CHECK(test, entry->vat == table_picks[idx].vat && table_check_words_for_entry(entry, &table_picks[idx]));
        table_book.entry[table_book.n_entries++].said = *entry;
    }
    if (old_count > 0u) CHECK(test, memcmp(table_before, table_book.entry, old_count * sizeof table_before[0]) == 0);
    table_saved_total += table_plan.count;
}

static bool table_commit_batch(ctest_t *test, core_arena_t *arena) {
    uint32_t old_count = table_book.n_entries;
    if (old_count > 0u) memcpy(table_before, table_book.entry, old_count * sizeof table_before[0]);
    if (!table_look_batch(arena) || !table_plan_batch()) return false;
    table_apply_batch(test, old_count);
    return true;
}

static void table_choose_picks(uint64_t *rng, uint32_t step) {
    table_pick_count = 0u;
    table_pick_ctx ctx = {.rng = rng, .all_mode = step > 0u, .want_vat = (step & 1u) != 0u};
    table_pick_nights(table_cur_views.nights, &ctx);
    table_pick_bills(table_cur_views.bills, &ctx);
    if (table_pick_count == 0u) {
        ctx.all_mode = true;
        table_pick_nights(table_cur_views.nights, &ctx);
        table_pick_bills(table_cur_views.bills, &ctx);
    }
    if (table_pick_count == 0u) {
        ctx.want_vat = !ctx.want_vat;
        table_pick_nights(table_cur_views.nights, &ctx);
        table_pick_bills(table_cur_views.bills, &ctx);
    }
}

static void table_check_seed(ctest_t *test, uint64_t seed) {
    uint64_t rng = seed + UINT64_C(0x13579BDF);
    table_build_month(seed);
    for (uint32_t step = 0u; step < TABLE_DRAIN_STEPS; step++) {
        table_reckon();
        CORE_ARENA_START(&table_arena, table_arena_buf);
        CHECK(test, table_gather_views(&table_arena, &table_cur_views));
        CHECK(test, table_check_head_and_nights(&table_cur_views));
        for (uint32_t idx = 0u; idx < table_gaps.count; idx++) {
            CHECK(test, table_check_gap_visible(&table_cur_views, &table_gaps.gap[idx], &table_arena));
        }
        table_choose_picks(&rng, step);
        if (table_pick_count == 0u) break;
        CHECK(test, table_commit_batch(test, &table_arena));
    }
    table_reckon();
    CHECK(test, table_only_multi_event_left());
}

static void table_run_range(ctest_t *test, uint64_t first, uint64_t last) {
    for (uint64_t seed = first; seed <= last; seed++) table_check_seed(test, seed);
    CHECK(test, table_saved_total > 0u && table_skipped_multi > 0u);
}

static void t_table_books_1_to_100(ctest_t *test) { table_run_range(test, 1u, 100u); }
static void t_table_books_101_to_200(ctest_t *test) { table_run_range(test, 101u, 200u); }
static void t_table_books_201_to_300(ctest_t *test) { table_run_range(test, 201u, 300u); }
static void t_table_books_301_to_400(ctest_t *test) { table_run_range(test, 301u, 400u); }
static void t_table_books_401_to_500(ctest_t *test) { table_run_range(test, 401u, 500u); }
static void t_table_books_501_to_600(ctest_t *test) { table_run_range(test, 501u, 600u); }
static void t_table_books_601_to_700(ctest_t *test) { table_run_range(test, 601u, 700u); }
static void t_table_books_701_to_800(ctest_t *test) { table_run_range(test, 701u, 800u); }
static void t_table_books_801_to_900(ctest_t *test) { table_run_range(test, 801u, 900u); }
static void t_table_books_901_to_1000(ctest_t *test) { table_run_range(test, 901u, 1000u); }
static void t_table_books_1001_to_1100(ctest_t *test) { table_run_range(test, 1001u, 1100u); }
static void t_table_books_1101_to_1200(ctest_t *test) { table_run_range(test, 1101u, 1200u); }
static void t_table_books_1201_to_1300(ctest_t *test) { table_run_range(test, 1201u, 1300u); }
static void t_table_books_1301_to_1400(ctest_t *test) { table_run_range(test, 1301u, 1400u); }
static void t_table_books_1401_to_1500(ctest_t *test) { table_run_range(test, 1401u, 1500u); }

CTEST_SUITE("ask_money_table_books",
            {"table_books_1_to_100", t_table_books_1_to_100},
            {"table_books_101_to_200", t_table_books_101_to_200},
            {"table_books_201_to_300", t_table_books_201_to_300},
            {"table_books_301_to_400", t_table_books_301_to_400},
            {"table_books_401_to_500", t_table_books_401_to_500},
            {"table_books_501_to_600", t_table_books_501_to_600},
            {"table_books_601_to_700", t_table_books_601_to_700},
            {"table_books_701_to_800", t_table_books_701_to_800},
            {"table_books_801_to_900", t_table_books_801_to_900},
            {"table_books_901_to_1000", t_table_books_901_to_1000},
            {"table_books_1001_to_1100", t_table_books_1001_to_1100},
            {"table_books_1101_to_1200", t_table_books_1101_to_1200},
            {"table_books_1201_to_1300", t_table_books_1201_to_1300},
            {"table_books_1301_to_1400", t_table_books_1301_to_1400},
            {"table_books_1401_to_1500", t_table_books_1401_to_1500})
