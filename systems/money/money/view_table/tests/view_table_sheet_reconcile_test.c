#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_table/tests/view_table_sheet_kit.h"
#include "systems/money/money/view_table/view_table_sheet.h"

enum { REC_ARENA_BYTES = 524288, REC_SEEDS = 100 };

static unsigned char rec_arena_bytes[REC_ARENA_BYTES];

static uint64_t next_rand(uint64_t *state) {
    uint64_t value = *state + UINT64_C(0x9E3779B97F4A7C15);
    *state = value;
    value = (value ^ (value >> 30u)) * UINT64_C(0xBF58476D1CE4E5B9);
    value = (value ^ (value >> 27u)) * UINT64_C(0x94D049BB133111EB);
    return value ^ (value >> 31u);
}

static const json_value_t *parse_part_after(uint32_t part, core_str_t after, core_arena_t *arena) {
    const char *text = table_test_written_after(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 31, part, after);
    size_t len = strlen(text);
    char *copy = core_arena_alloc(arena, len + 1u, 1u);
    const json_value_t *root = NULL;
    json_limits_t limits = {.max_depth = 16, .max_input = 262144, .max_string = 1024, .max_elements = 16384};
    if (copy == NULL) return NULL;
    memcpy(copy, text, len + 1u);
    if (json_parse(arena, (core_str_t){copy, len}, &limits, (json_output_t){&root, NULL}) != JSON_OK) return NULL;
    return root;
}

static const json_value_t *parse_part(uint32_t part, core_arena_t *arena) {
    return parse_part_after(part, (core_str_t){0}, arena);
}

static bool has_gap_for(uint32_t offset, uint32_t line) {
    uint32_t count = table_test_gaps.count < COSTS_GAPS_MAX ? table_test_gaps.count : COSTS_GAPS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &table_test_gaps.gap[index];
        if (gap->kind != COSTS_GAP_CREW && gap->kind != COSTS_GAP_LINE) continue;
        if (((gap->nights >> offset) & 1u) == 0u) continue;
        for (uint32_t slot = 0; slot < gap->n_lines && slot < COSTS_GAP_LINES_MAX; slot++) {
            if (gap->line[slot] == line) return true;
        }
    }
    return false;
}

static bool has_bill_gap(uint32_t line) {
    uint32_t count = table_test_gaps.count < COSTS_GAPS_MAX ? table_test_gaps.count : COSTS_GAPS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        const costs_gap *gap = &table_test_gaps.gap[index];
        if (gap->kind == COSTS_GAP_BILL && gap->n_lines > 0u && gap->line[0] == line) return true;
    }
    return false;
}

static void add_random_nightly(uint64_t *seed, uint32_t lines[COSTS_LINES_CAP], uint32_t count) {
    char name[16];
    for (uint32_t idx = 0; idx < count; idx++) {
        uint8_t how = (uint8_t)(MONEY_COSTS_PER_PERSON_NIGHT + (next_rand(seed) % 4u));
        (void)snprintf(name, sizeof name, "N%u", idx);
        lines[idx] = table_test_line(name, how, (next_rand(seed) % 10u == 0u) ? MONEY_COSTS_IS_ONCE : MONEY_COSTS_IS_COST);
        if (next_rand(seed) % 3u == 0u) table_test_position(lines[idx], (uint8_t)((idx % 8u) + 1u));
        if (next_rand(seed) % 4u != 0u) continue;
        table_test_rate(lines[idx], TABLE_TEST_FIRST + (int32_t)(next_rand(seed) % 12u), (int64_t)(next_rand(seed) % 5000u) + 500, false);
        table_test_usual(lines[idx], TABLE_TEST_FIRST + (int32_t)(next_rand(seed) % 12u), 4u);
    }
}

static void add_random_bills(uint64_t *seed, uint32_t count) {
    char name[16];
    for (uint32_t idx = 0; idx < count; idx++) {
        (void)snprintf(name, sizeof name, "B%u", idx);
        uint32_t bill = table_test_line(name, MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
        uint64_t roll = next_rand(seed) % 3u;
        if (roll == 1u) table_test_rate(bill, TABLE_TEST_SINCE, (int64_t)(next_rand(seed) % 90000u) + 1000, false);
        else if (roll == 2u) table_test_rate(bill, TABLE_TEST_SINCE, (int64_t)(next_rand(seed) % 90000u) + 1000, true);
    }
}

static void add_random_days(uint64_t *seed, const uint32_t lines[COSTS_LINES_CAP], uint32_t count) {
    for (uint32_t day = 0; day < 14u; day++) {
        if (next_rand(seed) % 3u == 0u) continue;
        table_test_event((uint8_t)(day + 1u), TABLE_TEST_FIRST + (int32_t)day, "Night", (uint8_t)((day % 2u) + 1u));
        if (next_rand(seed) % 4u != 0u) table_test_sales_add(TABLE_TEST_FIRST + (int32_t)day, (int64_t)(next_rand(seed) % 50000u), 0);
        for (uint32_t idx = 0; idx < count; idx++) {
            uint8_t event = table_test_book.line[lines[idx] - 1u].how == MONEY_COSTS_PER_PERSON_EVENT ? (uint8_t)(day + 1u) : 0u;
            if (next_rand(seed) % 2u == 0u) {
                table_test_entry_add((table_test_entry){.line = lines[idx], .day = TABLE_TEST_FIRST + (int32_t)day,
                                                        .event = event, .cents = (int64_t)(next_rand(seed) % 20000u) + 100});
            }
        }
    }
}

static void build_random_month(uint64_t *seed, uint32_t nightly_count, uint32_t bill_count) {
    uint32_t lines[COSTS_LINES_CAP];
    table_test_reset();
    table_test_vat(1900u, 700u, MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR);
    add_random_nightly(seed, lines, nightly_count);
    add_random_bills(seed, bill_count);
    add_random_days(seed, lines, nightly_count);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 31);
}

static bool sum_night_row(const json_value_t *row, uint32_t cols, int64_t *sum, uint32_t missing_tally[VIEW_TABLE_COLUMNS_MAX]) {
    char key[24];
    *sum = 0;
    for (uint32_t col = 0; col < cols; col++) {
        bool missing = false;
        int64_t cents = 0;
        (void)snprintf(key, sizeof key, "missing_%u", col + 1u);
        if (!json_get_bool(json_obj_get(row, core_str_from_cstr(key)), &missing)) return false;
        if (missing) missing_tally[col]++;
        (void)snprintf(key, sizeof key, "cost_%u_cents", col + 1u);
        if (!json_get_i64(json_obj_get(row, core_str_from_cstr(key)), &cents)) continue;
        *sum += cents;
    }
    return true;
}

static bool check_head_suggestion(const json_value_t *sug, int64_t missing_count) {
    core_str_t gap_key = {0};
    int64_t each_cents = 0;
    int64_t together_cents = 0;
    int64_t nights_count = 0;
    if (!json_get_str(json_obj_get(sug, core_str_from_cstr("gap")), &gap_key)) return false;
    const costs_gap *gap = costs_gaps_named(&table_test_gaps, gap_key);
    if (gap == NULL || !gap->suggested) return false;
    if (!json_get_i64(json_obj_get(sug, core_str_from_cstr("each_cents")), &each_cents) || each_cents != gap->each_cents) return false;
    if (!json_get_i64(json_obj_get(sug, core_str_from_cstr("nights_count")), &nights_count) || nights_count <= 0) return false;
    if (nights_count > missing_count) return false;
    if (!json_get_i64(json_obj_get(sug, core_str_from_cstr("together_cents")), &together_cents)) return false;
    return together_cents == gap->each_cents * (int64_t)gap->entries;
}

static bool check_all_suggestions(const json_value_t *sugs, const uint32_t missing_tally[VIEW_TABLE_COLUMNS_MAX]) {
    if (json_len(sugs) > VIEW_TABLE_SUGS_MAX) return false;
    for (size_t idx = 0u; idx < json_len(sugs); idx++) {
        const json_value_t *sug = json_at(sugs, idx);
        core_str_t gap_key = {0};
        if (!json_get_str(json_obj_get(sug, core_str_from_cstr("gap")), &gap_key)) return false;
        const costs_gap *gap = costs_gaps_named(&table_test_gaps, gap_key);
        if (gap == NULL || gap->n_lines == 0u) return false;
        uint32_t col = 0u;
        while (col < table_test_scratch.column_count && table_test_scratch.columns[col] != gap->line[0]) col++;
        if (col >= table_test_scratch.column_count || !check_head_suggestion(sug, missing_tally[col])) return false;
    }
    return true;
}

static uint32_t head_col_count(const json_value_t *head) {
    char key[16];
    core_str_t name = {0};
    if (json_len(head) != 1u) return 0u;
    const json_value_t *row = json_at(head, 0u);
    uint32_t cols = 0u;
    while (cols < VIEW_TABLE_COLUMNS_MAX) {
        (void)snprintf(key, sizeof key, "name_%u", cols + 1u);
        if (!json_get_str(json_obj_get(row, core_str_from_cstr(key)), &name)) break;
        cols++;
    }
    return cols;
}

static bool check_head_and_missing(const json_value_t *head, const json_value_t *sugs, const uint32_t missing_tally[VIEW_TABLE_COLUMNS_MAX],
                                   bool *saw_complete) {
    uint32_t cols = head_col_count(head);
    char key[16];
    const json_value_t *row = json_at(head, 0u);
    *saw_complete = false;
    for (uint32_t col = 0; col < cols; col++) {
        int64_t missing_count = -1;
        (void)snprintf(key, sizeof key, "missing_%u", col + 1u);
        if (!json_get_i64(json_obj_get(row, core_str_from_cstr(key)), &missing_count)) return false;
        if ((uint32_t)missing_count != missing_tally[col]) return false;
        if (missing_count == 0) *saw_complete = true;
        else if (*saw_complete) return false;
    }
    return check_all_suggestions(sugs, missing_tally);
}

static bool check_one_bill(const json_value_t *row, const costs_night_row *month_row, int64_t *sum) {
    bool known = false;
    bool missing = false;
    int64_t cents = 0;
    if (!json_get_bool(json_obj_get(row, core_str_from_cstr("known")), &known) || known != month_row->known) return false;
    if (!json_get_bool(json_obj_get(row, core_str_from_cstr("missing")), &missing) || missing != has_bill_gap(month_row->line)) return false;
    if (!known) return true;
    if (!json_get_i64(json_obj_get(row, core_str_from_cstr("cost_cents")), &cents) || cents != month_row->cents) return false;
    *sum += cents;
    return true;
}

static const costs_night_row *find_bill_row(core_str_t id) {
    uint32_t line = 0u;
    if (id.len < 6u || memcmp(id.ptr, "bill-", 5u) != 0) return NULL;
    for (size_t idx = 5u; idx < id.len; idx++) {
        if (id.ptr[idx] < '0' || id.ptr[idx] > '9') return NULL;
        line = line * 10u + (uint32_t)(id.ptr[idx] - '0');
    }
    for (uint32_t idx = 0u; idx < table_test_month.n_rows; idx++) {
        if (!table_test_month.row[idx].below && table_test_month.row[idx].line == line) return &table_test_month.row[idx];
    }
    return NULL;
}

static bool check_bill_row(const json_value_t *row, bool *saw_present, int64_t *sum) {
    core_str_t id = {0};
    if (!json_get_str(json_obj_get(row, core_str_from_cstr("id")), &id)) return false;
    const costs_night_row *month_row = find_bill_row(id);
    if (month_row == NULL || !check_one_bill(row, month_row, sum)) return false;
    if (!has_bill_gap(month_row->line)) *saw_present = true;
    else if (*saw_present) return false;
    return true;
}

static bool check_bills(const json_value_t *bills, int64_t *sum) {
    uint32_t count = (uint32_t)json_len(bills);
    uint32_t expected = 0u;
    bool saw_present = false;
    *sum = 0;
    for (uint32_t index = 0; index < table_test_month.n_rows; index++) {
        if (!table_test_month.row[index].below) expected++;
    }
    if (expected > VIEW_TABLE_BILLS_PAGE_MAX) expected = VIEW_TABLE_BILLS_PAGE_MAX;
    if (count != expected) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!check_bill_row(json_at(bills, index), &saw_present, sum)) return false;
    }
    return true;
}

static bool check_missing_never_dropped(void) {
    uint32_t shown_missing = 0u;
    uint32_t total_missing = 0u;
    for (uint32_t line = 1u; line <= table_test_book.n_lines; line++) {
        if (table_test_book.line[line - 1u].how == MONEY_COSTS_PER_MONTH) continue;
        bool line_missing = false;
        for (uint32_t offset = 0u; offset < 14u; offset++) {
            if (has_gap_for(offset, line)) line_missing = true;
        }
        if (line_missing) total_missing++;
    }
    for (uint32_t col = 0u; col < table_test_scratch.column_count; col++) {
        if (table_test_scratch.line_missing[table_test_scratch.columns[col] - 1u] > 0u) shown_missing++;
    }
    return shown_missing == (total_missing < VIEW_TABLE_COLUMNS_MAX ? total_missing : VIEW_TABLE_COLUMNS_MAX);
}

static const costs_month_night *find_month_night(core_str_t identity) {
    char date[WORDS_DATE_BYTES];
    if (identity.len != VIEW_TABLE_HEAD_ID_BYTES - 1u || identity.ptr[WORDS_DATE_BYTES] != '-') return NULL;
    core_str_t day_part = {identity.ptr, WORDS_DATE_BYTES};
    for (uint32_t idx = 0; idx < table_test_month.n_nights; idx++) {
        size_t len = words_date_text(table_test_month.night[idx].day, date, sizeof date);
        if (core_str_eq((core_str_t){date, len}, day_part)) return &table_test_month.night[idx];
    }
    return NULL;
}

static void check_small_nights_page(ctest_t *test, const json_value_t *nights, uint32_t cols, uint32_t tally[VIEW_TABLE_COLUMNS_MAX],
                                    uint32_t *seen, int64_t *total_nights, char last_id[VIEW_TABLE_HEAD_ID_BYTES]) {
    for (size_t idx = 0; idx < json_len(nights); idx++) {
        const json_value_t *row = json_at(nights, idx);
        int64_t row_sum = 0;
        core_str_t identity = {0};
        CHECK(test, json_get_str(json_obj_get(row, core_str_from_cstr("id")), &identity));
        const costs_month_night *night = find_month_night(identity);
        CHECK(test, night != NULL && sum_night_row(row, cols, &row_sum, tally));
        if (night != NULL) CHECK_EQ_I64(test, row_sum, night->cost_cents);
        *total_nights += row_sum;
        (*seen)++;
        if (identity.len > 0u && identity.len < VIEW_TABLE_HEAD_ID_BYTES) {
            memcpy(last_id, identity.ptr, identity.len);
            last_id[identity.len] = '\0';
        }
    }
}

static const json_value_t *parse_nights_after(core_str_t after, core_arena_t *arena) {
    return parse_part_after(VIEW_TABLE_PART_NIGHTS, after, arena);
}

static void check_small_nights(ctest_t *test, const json_value_t *first_page, uint32_t cols, uint32_t tally[VIEW_TABLE_COLUMNS_MAX],
                               core_arena_t *arena) {
    int64_t total_nights = 0;
    uint32_t seen = 0u;
    char last_id[VIEW_TABLE_HEAD_ID_BYTES] = {0};
    const json_value_t *page = first_page;
    while (page != NULL && json_len(page) > 0u) {
        check_small_nights_page(test, page, cols, tally, &seen, &total_nights, last_id);
        if (json_len(page) < VIEW_TABLE_NIGHTS_PAGE_MAX) break;
        page = parse_nights_after(core_str_from_cstr(last_id), arena);
    }
    CHECK_EQ_U64(test, seen, table_test_month.n_nights);
    CHECK_EQ_I64(test, total_nights, table_test_month.night_cents);
}

static void check_small_month(ctest_t *test, uint64_t *seed) {
    core_arena_t arena;
    uint32_t missing_tally[VIEW_TABLE_COLUMNS_MAX] = {0};
    int64_t total_bills = 0;
    bool saw_complete = false;
    CHECK(test, core_arena_init(&arena, rec_arena_bytes, sizeof rec_arena_bytes));
    build_random_month(seed, 1u + (uint32_t)(next_rand(seed) % VIEW_TABLE_COLUMNS_MAX), (uint32_t)(next_rand(seed) % 6u));
    const json_value_t *nights = parse_part(VIEW_TABLE_PART_NIGHTS, &arena);
    const json_value_t *head = parse_part(VIEW_TABLE_PART_HEAD, &arena);
    const json_value_t *sugs = parse_part(VIEW_TABLE_PART_SUGS, &arena);
    const json_value_t *bills = parse_part(VIEW_TABLE_PART_BILLS, &arena);
    CHECK(test, nights != NULL && head != NULL && bills != NULL);
    check_small_nights(test, nights, head_col_count(head), missing_tally, &arena);
    CHECK(test, check_head_and_missing(head, sugs, missing_tally, &saw_complete));
    CHECK(test, check_bills(bills, &total_bills));
    CHECK_EQ_I64(test, total_bills, table_test_month.month_cents);
}

static void t_random_small_months_agree_to_the_cent(ctest_t *test) {
    uint64_t seed = UINT64_C(0x123456789ABCDEF0);
    for (uint32_t run = 0; run < REC_SEEDS; run++) check_small_month(test, &seed);
}

static bool tally_all_wide_nights(const json_value_t *first_page, uint32_t cols, uint32_t tally[VIEW_TABLE_COLUMNS_MAX],
                                  core_arena_t *arena) {
    char last_id[VIEW_TABLE_HEAD_ID_BYTES] = {0};
    const json_value_t *page = first_page;
    while (page != NULL && json_len(page) > 0u) {
        for (size_t idx = 0; idx < json_len(page); idx++) {
            const json_value_t *row = json_at(page, idx);
            int64_t row_sum = 0;
            core_str_t id = {0};
            if (!sum_night_row(row, cols, &row_sum, tally) || !json_get_str(json_obj_get(row, core_str_from_cstr("id")), &id)) return false;
            if (id.len > 0u && id.len < VIEW_TABLE_HEAD_ID_BYTES) {
                memcpy(last_id, id.ptr, id.len);
                last_id[id.len] = '\0';
            }
        }
        if (json_len(page) < VIEW_TABLE_NIGHTS_PAGE_MAX) break;
        page = parse_nights_after(core_str_from_cstr(last_id), arena);
    }
    return true;
}

static void t_random_wide_months_never_drop_missing(ctest_t *test) {
    uint64_t seed = UINT64_C(0x0FEDCBA987654321);
    core_arena_t arena;
    for (uint32_t run = 0; run < REC_SEEDS; run++) {
        uint32_t missing_tally[VIEW_TABLE_COLUMNS_MAX] = {0};
        int64_t total_bills = 0;
        bool saw_complete = false;
        CHECK(test, core_arena_init(&arena, rec_arena_bytes, sizeof rec_arena_bytes));
        build_random_month(&seed, VIEW_TABLE_COLUMNS_MAX + 1u + (uint32_t)(next_rand(&seed) % 10u), 2u + (uint32_t)(next_rand(&seed) % 5u));
        const json_value_t *nights = parse_part(VIEW_TABLE_PART_NIGHTS, &arena);
        const json_value_t *head = parse_part(VIEW_TABLE_PART_HEAD, &arena);
        const json_value_t *sugs = parse_part(VIEW_TABLE_PART_SUGS, &arena);
        const json_value_t *bills = parse_part(VIEW_TABLE_PART_BILLS, &arena);
        CHECK(test, nights != NULL && head != NULL && bills != NULL);
        CHECK(test, check_missing_never_dropped());
        CHECK(test, tally_all_wide_nights(nights, head_col_count(head), missing_tally, &arena));
        CHECK(test, check_head_and_missing(head, sugs, missing_tally, &saw_complete));
        CHECK(test, check_bills(bills, &total_bills));
    }
}

CTEST_SUITE("view_table_sheet_reconcile",
            {"random_small_months_agree_to_the_cent", t_random_small_months_agree_to_the_cent},
            {"random_wide_months_never_drop_missing", t_random_wide_months_never_drop_missing})
