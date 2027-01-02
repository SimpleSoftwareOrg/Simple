#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_table/tests/view_table_sheet_kit.h"
#include "systems/money/money/view_table/view_table_sheet.h"

static void copy_id_from_json(const char *json, const char *needle, char out[VIEW_TABLE_HEAD_ID_BYTES]) {
    const char *found = strstr(json, needle);
    memset(out, 0, VIEW_TABLE_HEAD_ID_BYTES);
    if (found == NULL) return;
    found += 6;
    if (strlen(found) < VIEW_TABLE_HEAD_ID_BYTES - 1u) return;
    memcpy(out, found, VIEW_TABLE_HEAD_ID_BYTES - 1u);
}

static void t_unit_and_vat_flip_change_head_and_night_id(ctest_t *test) {
    char head_before[VIEW_TABLE_HEAD_ID_BYTES];
    char head_after[VIEW_TABLE_HEAD_ID_BYTES];
    char night_before[VIEW_TABLE_HEAD_ID_BYTES];
    char night_after[VIEW_TABLE_HEAD_ID_BYTES];
    table_test_reset();
    uint32_t clean = table_test_line("Cleaning", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    table_test_usual(clean, TABLE_TEST_FIRST, 8u);
    table_test_event(1u, TABLE_TEST_FIRST, "Opening", 0u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2);
    copy_id_from_json(table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_HEAD), "\"id\":\"2027-01-01-", head_before);
    copy_id_from_json(table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_NIGHTS), "\"id\":\"2027-01-01-", night_before);
    table_test_rate(clean, TABLE_TEST_FIRST, 2500, false);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2);
    copy_id_from_json(table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_HEAD), "\"id\":\"2027-01-01-", head_after);
    copy_id_from_json(table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_NIGHTS), "\"id\":\"2027-01-01-", night_after);
    CHECK(test, head_before[0] != '\0' && head_after[0] != '\0' && strcmp(head_before, head_after) != 0);
    CHECK(test, night_before[0] != '\0' && night_after[0] != '\0' && strcmp(night_before, night_after) != 0);
    CHECK(test, strcmp(head_before, night_before) == 0 && strcmp(head_after, night_after) == 0);
}

static void t_column_change_replaces_night_ids_and_cursor(ctest_t *test) {
    char night_one[VIEW_TABLE_HEAD_ID_BYTES];
    char night_two[VIEW_TABLE_HEAD_ID_BYTES];
    table_test_reset();
    uint32_t alpha = table_test_line("Alpha", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    table_test_rate(alpha, TABLE_TEST_FIRST, 10000, false);
    for (int32_t day = 0; day < 14; day++) table_test_event((uint8_t)(day + 1), TABLE_TEST_FIRST + day, "Gig", 0u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 15);
    copy_id_from_json(table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 15, VIEW_TABLE_PART_NIGHTS), "\"id\":\"2027-01-12-", night_one);
    uint32_t beta = table_test_line("Beta", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    table_test_rate(beta, TABLE_TEST_FIRST, 10000, false);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 15);
    copy_id_from_json(table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 15, VIEW_TABLE_PART_NIGHTS), "\"id\":\"2027-01-12-", night_two);
    CHECK(test, night_one[0] != '\0' && night_two[0] != '\0' && strcmp(night_one, night_two) != 0);
    costs_month_input input = {.book = &table_test_book, .venue = &table_test_venue, .sales = &table_test_sales,
                               .first = TABLE_TEST_FIRST, .tonight = TABLE_TEST_FIRST + 15};
    view_table_sheet_read read = {.input = &input, .month = &table_test_month, .gaps = &table_test_gaps,
                                  .scratch = &table_test_scratch, .part = VIEW_TABLE_PART_NIGHTS};
    CHECK_EQ_U64(test, view_table_sheet_before(&read, core_str_from_cstr(night_one)), 0u);
    CHECK_EQ_U64(test, view_table_sheet_before(&read, core_str_from_cstr(night_two)), 12u);
}

static void t_hidden_future_rate_bill_and_bill_only_head_shown(ctest_t *test) {
    table_test_reset();
    uint32_t rent = table_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    table_test_rate(rent, TABLE_TEST_FIRST + 35, 100000, false);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32);
    CHECK_EQ_U64(test, table_test_month.n_rows, 0u);
    CHECK_EQ_U64(test, table_test_gaps.count, 1u);
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head, "\"id\":\"2027-01-01-") && table_test_says(head, "\"month_day\":\"2027-01-01\""));
    const char *bills = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_BILLS);
    CHECK(test, table_test_says(bills, "\"id\":\"bill-1\",\"name\":\"Rent\",\"known\":false,\"missing\":true,\"estimated\":false"));
}

static void t_ten_missing_bills_cap_at_eight_and_count_rest(ctest_t *test) {
    char name[16];
    table_test_reset();
    for (uint32_t idx = 1u; idx <= 10u; idx++) {
        CHECK(test, snprintf(name, sizeof name, "Bill%u", idx) > 0);
        CHECK(test, table_test_line(name, MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST) == idx);
    }
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32);
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head, "\"more_bills\":2"));
    const char *bills = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_BILLS);
    CHECK(test, table_test_says(bills, "\"id\":\"bill-8\"") && !table_test_says(bills, "\"id\":\"bill-9\""));
    bool accepted = false;
    uint32_t bytes = table_test_collect(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_BILLS, &accepted);
    rows_data data;
    rows_place row = {0};
    CHECK(test, accepted && rows_data_open(&data, table_test_reply, bytes, &view_table_bills_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, row, view_table_bills_table.shape), 0u);
}

static void t_two_events_suggestion_reports_per_event_and_entries(ctest_t *test) {
    table_test_reset();
    uint32_t ushers = table_test_line("Ushers", MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    table_test_rate(ushers, TABLE_TEST_FIRST + 5, 5000, false);
    table_test_usual(ushers, TABLE_TEST_FIRST + 5, 8u);
    table_test_event(1u, TABLE_TEST_FIRST, "Early", 0u);
    table_test_event(2u, TABLE_TEST_FIRST, "Late", 0u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2);
    const char *sugs = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_SUGS);
    CHECK(test, table_test_says(sugs, "\"each_cents\":10000,\"together_cents\":20000,\"nights_count\":1,\"per\":\"event\",\"entries_count\":2"));
}

static void t_multiple_suggestions_per_line_and_cap_five(ctest_t *test) {
    table_test_reset();
    uint32_t clean = table_test_line("Cleaning", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    table_test_rate(clean, TABLE_TEST_FIRST + 1, 1000, false);
    table_test_rate(clean, TABLE_TEST_FIRST + 5, 2000, false);
    table_test_usual(clean, TABLE_TEST_FIRST + 10, 8u);
    table_test_event(1u, TABLE_TEST_FIRST, "Day1", 0u);
    table_test_event(2u, TABLE_TEST_FIRST + 6, "Day7", 0u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 8);
    const char *sugs = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 8, VIEW_TABLE_PART_SUGS);
    CHECK(test, table_test_says(sugs, "\"each_cents\":2000") && table_test_says(sugs, "\"each_cents\":4000"));
    CHECK(test, table_test_says(sugs, "\"id\":\"line-1\"") && table_test_says(sugs, "\"id\":\"line-1-07\""));
}

static void t_six_suggestions_across_columns_cap_at_five(ctest_t *test) {
    char name[16];
    table_test_reset();
    for (uint32_t idx = 1u; idx <= 3u; idx++) {
        CHECK(test, snprintf(name, sizeof name, "Line%u", idx) > 0);
        uint32_t line = table_test_line(name, MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
        table_test_rate(line, TABLE_TEST_FIRST + 1, 1000, false);
        table_test_rate(line, TABLE_TEST_FIRST + 5, 2000, false);
        table_test_usual(line, TABLE_TEST_FIRST + 10, 8u);
    }
    table_test_event(1u, TABLE_TEST_FIRST, "Day1", 0u);
    table_test_event(2u, TABLE_TEST_FIRST + 6, "Day7", 0u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 8);
    bool accepted = false;
    uint32_t bytes = table_test_collect(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 8, VIEW_TABLE_PART_SUGS, &accepted);
    rows_data data;
    rows_place row = {0};
    uint32_t count = 0u;
    CHECK(test, accepted && rows_data_open(&data, table_test_reply, bytes, &view_table_sugs_table));
    while (rows_data_next(&data, &row)) count++;
    CHECK_EQ_U64(test, count, VIEW_TABLE_SUGS_MAX);
}

static void t_miss_nights_say_the_whole_month_on_every_page(ctest_t *test) {
    char cursor[VIEW_TABLE_HEAD_ID_BYTES];
    table_test_reset();
    uint32_t clean = table_test_line("Cleaning", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    table_test_usual(clean, TABLE_TEST_FIRST, 8u);
    for (int32_t day = 0; day < 14; day++) table_test_event((uint8_t)(day + 1), TABLE_TEST_FIRST + day, "Gig", 0u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 15);
    const char *head_one = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 15, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head_one, "\"miss_nights\":14"));
    const char *page_one = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 15, VIEW_TABLE_PART_NIGHTS);
    copy_id_from_json(page_one, "\"id\":\"2027-01-12-", cursor);
    const char *head_two = table_test_written_after(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 15, VIEW_TABLE_PART_HEAD,
                                                    core_str_from_cstr(cursor));
    CHECK(test, table_test_says(head_two, "\"miss_nights\":14"));
}

CTEST_SUITE("view_table_sheet_cure",
            {"unit_and_vat_flip_change_head_and_night_id", t_unit_and_vat_flip_change_head_and_night_id},
            {"column_change_replaces_night_ids_and_cursor", t_column_change_replaces_night_ids_and_cursor},
            {"hidden_future_rate_bill_and_bill_only_head_shown", t_hidden_future_rate_bill_and_bill_only_head_shown},
            {"ten_missing_bills_cap_at_eight_and_count_rest", t_ten_missing_bills_cap_at_eight_and_count_rest},
            {"two_events_suggestion_reports_per_event_and_entries", t_two_events_suggestion_reports_per_event_and_entries},
            {"multiple_suggestions_per_line_and_cap_five", t_multiple_suggestions_per_line_and_cap_five},
            {"six_suggestions_across_columns_cap_at_five", t_six_suggestions_across_columns_cap_at_five},
            {"miss_nights_say_the_whole_month_on_every_page", t_miss_nights_say_the_whole_month_on_every_page})
