#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"
#include "systems/money/money/view_till/view_till_sheet.h"

enum { TILL_FIRST = 20819, TILL_JSON_BYTES = 16384, TILL_OFFSET_S = 7200 };

static costs_month_scratch till_scratch;
static view_till_days till_days;
static unsigned char till_reply[ROWS_TAIL_MAX];
static char till_json[TILL_JSON_BYTES];

static void till_reset(void) {
    costs_night_kit_reset();
    memset(&till_scratch, 0, sizeof till_scratch);
    memset(&till_days, 0, sizeof till_days);
}

static void till_sales(int32_t day, int64_t bar, uint32_t receipts) {
    money_sales_shared_night *night = &kit_sales_state.nights[kit_sales_state.n_nights++];
    *night = (money_sales_shared_night){.night = day, .source = MONEY_SOURCE_RECEIPTS, .bar_cents = bar, .receipts = receipts};
}

static void till_last_has(int64_t door, uint32_t voided) {
    money_sales_shared_night *night = &kit_sales_state.nights[kit_sales_state.n_nights - 1u];
    night->door_cents = door;
    night->voided = voided;
}

static void till_mark(int32_t day, uint8_t state) {
    kit_book.days[kit_book.n_days++] = (uint16_t)((uint32_t)(day - MONEY_COSTS_DAYS_FIRST) * 2u +
                                                  (state == MONEY_COSTS_DAY_IS_NIGHT ? 1u : 0u));
}

static void till_find(int32_t first, int32_t tonight) {
    costs_month_input input = {.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state,
                               .first = first, .tonight = tonight};
    view_till_find(&input, &till_scratch, &till_days);
}

static core_str_t till_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *till_write_rows(rows_data *data, const rows_words *words, core_buf_t *out) {
    rows_place row = {0};
    json_writer_t writer;
    uint32_t count = 0u;
    core_buf_put_char(out, '[');
    while (rows_data_next(data, &row)) {
        if (count++ > 0u) core_buf_put_char(out, ',');
        if (!json_w_init(&writer, out) || !rows_data_write(data, row, words, &writer) || !json_w_done(&writer)) return "not written";
    }
    core_buf_put_char(out, ']');
    if (core_buf_overflow(out)) return "overflow";
    till_json[core_buf_len(out)] = '\0';
    return till_json;
}

static const char *till_render(int32_t first, uint32_t part) {
    static face_words told = {.base_offset_s = TILL_OFFSET_S};
    const rows_words words = {.place = till_json, .capacity = sizeof till_json - 1u, .shown = till_shown,
                              .context = &told, .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    view_till_sheet_read read = {.days = &till_days, .first = first, .part = part};
    uint32_t bytes = 0u;
    rows_data data;
    core_buf_t out;
    if (!view_till_sheet_collect(&read, till_reply, sizeof till_reply, &bytes)) return "refused";
    if (bytes == 0u) return "[]";
    if (!rows_data_open(&data, till_reply, bytes, &view_till_sheet_table)) return "bad data";
    if (!core_buf_init(&out, till_json, sizeof till_json - 1u)) return "no room";
    return till_write_rows(&data, &words, &out);
}

static void till_seed_mixed(void) {
    till_reset();
    till_sales(TILL_FIRST + 1, 1600, 2u);
    till_mark(TILL_FIRST + 1, MONEY_COSTS_DAY_IS_TILL);
    till_sales(TILL_FIRST + 2, 2400, 4u);
    till_last_has(600, 1u);
    till_sales(TILL_FIRST + 3, 1800, 3u);
    till_mark(TILL_FIRST + 3, MONEY_COSTS_DAY_IS_NIGHT);
    till_sales(TILL_FIRST + 4, 900, 1u);
    kit_event(1u, TILL_FIRST + 4, 0);
    till_sales(TILL_FIRST + 5, 1100, 2u);
    till_mark(TILL_FIRST + 5, MONEY_COSTS_DAY_IS_TILL);
    till_sales(TILL_FIRST + 6, 3300, 5u);
    till_sales(TILL_FIRST + 7, 4400, 6u);
    till_sales(TILL_FIRST + 8, 5500, 7u);
    kit_event(2u, TILL_FIRST + 8, 0);
    kit_cancel(2u);
    till_find(TILL_FIRST, TILL_FIRST + 7);
}

static void t_order_filters_and_parts(ctest_t *test) {
    const char *open_json;
    const char *all_json;
    till_seed_mixed();
    CHECK_EQ_U64(test, till_days.open_count, 2u);
    CHECK_EQ_U64(test, till_days.count, 4u);
    open_json = till_render(TILL_FIRST, VIEW_TILL_PART_OPEN);
    CHECK(test, strstr(open_json, "\"id\":\"2027-01-03\",\"day\":\"2027-01-03\",\"state\":\"open\",\"income_cents\":3000,"
                                  "\"receipts\":4,\"voided\":1,\"to_night\":\"night:2027-01-03\"") != NULL);
    CHECK(test, strstr(open_json, "2027-01-07") != NULL && strstr(open_json, "2027-01-02") == NULL);
    all_json = till_render(TILL_FIRST, VIEW_TILL_PART_ALL);
    CHECK(test, strstr(all_json, "2027-01-03") < strstr(all_json, "2027-01-07"));
    CHECK(test, strstr(all_json, "2027-01-07") < strstr(all_json, "2027-01-02"));
    CHECK(test, strstr(all_json, "2027-01-02") < strstr(all_json, "2027-01-06"));
}

static void t_voided_and_overflow_and_excluded(ctest_t *test) {
    const char *all_json;
    till_reset();
    till_sales(TILL_FIRST + 1, 1600, 2u);
    till_sales(TILL_FIRST + 2, 9007199254740991, 3u);
    till_last_has(1, 2u);
    till_sales(TILL_FIRST + 3, 2000, 1u);
    uint32_t line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_entry((kit_said){line, TILL_FIRST + 3, 0, 0, MONEY_COSTS_ENTRY_REAL, 500});
    till_find(TILL_FIRST, TILL_FIRST + 5);
    CHECK_EQ_U64(test, till_days.count, 2u);
    all_json = till_render(TILL_FIRST, VIEW_TILL_PART_ALL);
    CHECK(test, strstr(all_json, "\"id\":\"2027-01-02\",\"day\":\"2027-01-02\",\"state\":\"open\",\"income_cents\":1600,"
                                 "\"receipts\":2,\"to_night\":\"night:2027-01-02\"") != NULL);
    CHECK(test, strstr(all_json, "\"id\":\"2027-01-03\",\"day\":\"2027-01-03\",\"state\":\"open\",\"receipts\":3,"
                                 "\"voided\":2,\"to_night\":\"night:2027-01-03\"") != NULL);
}

static void t_empty_month_and_has_and_guards(ctest_t *test) {
    unsigned char place[8] = {0};
    uint32_t bytes = 99u;
    view_till_sheet_read bad = {.days = &till_days, .first = TILL_FIRST, .part = 3u};
    till_reset();
    till_find(TILL_FIRST, TILL_FIRST);
    CHECK_EQ_U64(test, till_days.count, 0u);
    CHECK(test, !view_till_sheet_has(NULL, VIEW_TILL_PART_OPEN));
    CHECK(test, !view_till_sheet_has(&till_days, VIEW_TILL_PART_OPEN));
    CHECK(test, !view_till_sheet_has(&till_days, VIEW_TILL_PART_ALL));
    CHECK_EQ_STR(test, till_render(TILL_FIRST, VIEW_TILL_PART_ALL), "[]");
    CHECK(test, !view_till_sheet_collect(&bad, place, sizeof place, &bytes) && bytes == 0u);
    CHECK(test, !view_till_sheet_collect(NULL, place, sizeof place, &bytes) && bytes == 0u);
    bad.part = VIEW_TILL_PART_OPEN;
    bad.first = VIEW_TILL_SHEET_DAY_MIN - 1;
    CHECK(test, !view_till_sheet_collect(&bad, place, sizeof place, &bytes) && bytes == 0u);
}

static void t_no_question_before_the_first_day_that_can_be_answered(ctest_t *test) {
    enum { TILL_BEFORE = MONEY_COSTS_DAYS_FIRST - 31, TILL_BAR = 1600 };
    till_reset();
    till_sales(TILL_BEFORE + 6, TILL_BAR, 1u);
    till_find(TILL_BEFORE, MONEY_COSTS_DAYS_FIRST);
    CHECK_EQ_U64(test, till_days.count, 0u);
    till_reset();
    till_sales(MONEY_COSTS_DAYS_FIRST + 6, TILL_BAR, 1u);
    till_find(MONEY_COSTS_DAYS_FIRST, MONEY_COSTS_DAYS_FIRST + 20);
    CHECK_EQ_U64(test, till_days.open_count, 1u);
}

static void t_table_facts_and_module_pure(ctest_t *test) {
    CHECK(test, rows_table_facts(&view_till_sheet_table));
    CHECK(test, rows_table_ids(&view_till_sheet_table, view_till_sheet_table.shape));
    for (uint32_t index = 0u; index < view_till_sheet_table.column_count; index++) {
        CHECK_EQ_U64(test, view_till_sheet_table.columns[index].class, ROWS_CLASS_PAY);
    }
    CHECK_EQ_U64(test, view_till_module.handler_count, 0u);
    CHECK_EQ_U64(test, view_till_module.read_count, 0u);
    CHECK_EQ_U64(test, view_till_module.selector_count, 0u);
    CHECK_EQ_U64(test, view_till_module.slot_count, 0u);
    CHECK_EQ_U64(test, view_till_module.state_bytes, 0u);
}

static void t_only_till_days_has_false_for_open_and_true_for_all(ctest_t *test) {
    till_reset();
    till_sales(TILL_FIRST + 2, 1200, 1u);
    till_mark(TILL_FIRST + 2, MONEY_COSTS_DAY_IS_TILL);
    till_find(TILL_FIRST, TILL_FIRST + 5);
    CHECK_EQ_U64(test, till_days.open_count, 0u);
    CHECK_EQ_U64(test, till_days.count, 1u);
    CHECK(test, !view_till_sheet_has(&till_days, VIEW_TILL_PART_OPEN));
    CHECK(test, view_till_sheet_has(&till_days, VIEW_TILL_PART_ALL));
    CHECK_EQ_STR(test, till_render(TILL_FIRST, VIEW_TILL_PART_OPEN), "[]");
}

CTEST_SUITE("view_till_sheet",
            {"order_filters_and_parts", t_order_filters_and_parts},
            {"voided_and_overflow_and_excluded", t_voided_and_overflow_and_excluded},
            {"empty_month_and_has_and_guards", t_empty_month_and_has_and_guards},
            {"no_question_before_the_first_day_that_can_be_answered", t_no_question_before_the_first_day_that_can_be_answered},
            {"table_facts_and_module_pure", t_table_facts_and_module_pure},
            {"only_till_days_has_false_for_open_and_true_for_all", t_only_till_days_has_false_for_open_and_true_for_all})
