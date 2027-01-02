#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_table/tests/view_table_sheet_kit.h"
#include "systems/money/money/view_table/view_table_sheet.h"

static void picture_events(uint32_t deejay) {
    table_test_event(1u, TABLE_TEST_FIRST, "Friday Pulse", 1u);
    table_test_event(2u, TABLE_TEST_FIRST + 2, "Early Set", 1u);
    table_test_event(3u, TABLE_TEST_FIRST + 2, "Late Set", 1u);
    table_test_sales_add(TABLE_TEST_FIRST, 119000, 0);
    table_test_sales_add(TABLE_TEST_FIRST + 2, 238000, 0);
    table_test_entry_add((table_test_entry){.line = deejay, .day = TABLE_TEST_FIRST, .event = 0u, .cents = 40000});
    table_test_entry_add((table_test_entry){.line = deejay, .day = TABLE_TEST_FIRST + 2, .event = 0u, .cents = 50000});
    table_test_entry_add((table_test_entry){.line = deejay, .day = TABLE_TEST_FIRST + 2, .event = 0u, .cents = 25000});
}

static void picture_setup(void) {
    table_test_reset();
    uint32_t deejay = table_test_line("Deejay", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t barman = table_test_line("Barman", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    uint32_t host = table_test_line("Host", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    (void)table_test_line("Power", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    uint32_t rent = table_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    uint32_t water = table_test_line("Water", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    table_test_vat(1900u, 700u, MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR);
    table_test_rate(barman, TABLE_TEST_FIRST + 2, 2000, false);
    table_test_usual(barman, TABLE_TEST_FIRST + 2, 16u);
    table_test_position(host, 1u);
    table_test_rate(rent, TABLE_TEST_SINCE, 150000, false);
    table_test_rate(water, TABLE_TEST_SINCE, 30000, true);
    picture_events(deejay);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32);
}

static void t_picture_writes_nights_oldest_first(ctest_t *test) {
    picture_setup();
    const char *nights = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_NIGHTS);
    const char *first_pos = strstr(nights, "\"id\":\"2027-01-01-");
    const char *second_pos = strstr(nights, "\"id\":\"2027-01-03-");
    CHECK(test, first_pos != NULL && second_pos != NULL && first_pos < second_pos);
    CHECK(test, table_test_says(nights, "\"name\":\"Friday Pulse\",\"came_in_cents\":119000,"));
    CHECK(test, table_test_says(nights, "\"name\":\"Early Set, Late Set\",\"came_in_cents\":238000,"));
    CHECK(test, table_test_says(nights, "\"missing_1\":true,\"missing_2\":true,\"cost_3_cents\":40000,\"missing_3\":false"));
    CHECK(test, table_test_says(nights, "\"cost_1_cents\":null,\"cost_2_cents\":null,"));
}

static void check_picture_head_columns(ctest_t *test, const char *head) {
    CHECK(test, table_test_says(head, "\"name_1\":\"Host\""));
    CHECK(test, table_test_says(head, "\"name_2\":\"Barman\""));
    CHECK(test, table_test_says(head, "\"name_3\":\"Deejay\""));
    CHECK(test, table_test_says(head, "\"unit_1\":\"money\""));
    CHECK(test, table_test_says(head, "\"unit_2\":\"hours\""));
    CHECK(test, table_test_says(head, "\"unit_3\":\"money\""));
}

static void check_picture_head_missing(ctest_t *test, const char *head) {
    CHECK(test, table_test_says(head, "\"missing_1\":2"));
    CHECK(test, table_test_says(head, "\"missing_2\":1"));
    CHECK(test, table_test_says(head, "\"missing_3\":0"));
    CHECK(test, !table_test_says(head, "\"sugs\""));
}

static void t_picture_writes_head_with_suggestion(ctest_t *test) {
    picture_setup();
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head, "\"id\":\"2027-01-01-"));
    CHECK(test, table_test_says(head, "\"month_day\":\"2027-01-01\",\"left_out_count\":0,\"miss_nights\":0,\"more_bills\":0,"));
    check_picture_head_columns(test, head);
    check_picture_head_missing(test, head);
    const char *sugs = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_SUGS);
    CHECK(test, table_test_says(sugs, "[{\"id\":\"line-2\",\"name\":\"Barman\",\"month_day\":\"2027-01-01\","
                                      "\"gap\":\"line-2\",\"each_cents\":8000,\"together_cents\":8000,\"nights_count\":1,"
                                      "\"per\":\"night\",\"entries_count\":1}]"));
}

static void t_picture_writes_bills_missing_first(ctest_t *test) {
    picture_setup();
    const char *bills = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_BILLS);
    const char *power = strstr(bills, "\"id\":\"bill-4\"");
    const char *water = strstr(bills, "\"id\":\"bill-6\"");
    const char *rent = strstr(bills, "\"id\":\"bill-5\"");
    CHECK(test, power != NULL && water != NULL && rent != NULL && power < water && water < rent);
    CHECK(test, table_test_says(bills, "\"id\":\"bill-4\",\"name\":\"Power\",\"known\":false,\"missing\":true,\"estimated\":false,"
                                       "\"vat_known\":false"));
    CHECK(test, table_test_says(bills, "\"id\":\"bill-6\",\"name\":\"Water\",\"known\":true,\"cost_cents\":30000,\"each_cents\":30000,"
                                       "\"missing\":true,\"estimated\":true,\"vat_known\":true"));
    CHECK(test, table_test_says(bills, "\"id\":\"bill-5\",\"name\":\"Rent\",\"known\":true,\"cost_cents\":150000,"
                                       "\"missing\":false,\"estimated\":false,\"vat_known\":true,\"each_cents\":null,\"amount\":null,\"vat\":null"));
}

static void check_one_table(ctest_t *test, const rows_table *table) {
    CHECK(test, rows_table_facts(table));
    CHECK(test, rows_table_ids(table, table->shape));
    for (uint32_t index = 0; index < table->column_count; index++) {
        bool is_id = strcmp(table->columns[index].name, "id") == 0;
        CHECK_EQ_U64(test, table->columns[index].class, is_id ? ROWS_CLASS_OPEN : ROWS_CLASS_PAY);
    }
    const rows_field *identity = rows_table_column(table, table->shape, core_str_from_cstr("id"));
    CHECK(test, identity != NULL && identity->rank == ROWS_RANK_ALWAYS && identity->class == ROWS_CLASS_OPEN);
}

static void t_every_table_is_facts_about_pay(ctest_t *test) {
    check_one_table(test, &view_table_nights_table);
    check_one_table(test, &view_table_head_table);
    check_one_table(test, &view_table_bills_table);
    check_one_table(test, &view_table_sugs_table);
    const rows_field *input = rows_table_column(&view_table_nights_table, view_table_nights_table.shape, core_str_from_cstr("number_1"));
    const rows_field *amount = rows_table_column(&view_table_bills_table, view_table_bills_table.shape, core_str_from_cstr("amount"));
    CHECK(test, input != NULL && input->kind == ROWS_COLUMN_NUMBER && input->field == ROWS_FIELD_NUMBER);
    CHECK(test, amount != NULL && amount->field == ROWS_FIELD_MONEY);
}

static void t_module_reads_handles_and_stores_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, view_table_module.handler_count, 0);
    CHECK_EQ_U64(test, view_table_module.read_count, 0);
    CHECK_EQ_U64(test, view_table_module.selector_count, 0);
    CHECK_EQ_U64(test, view_table_module.slot_count, 0);
    CHECK_EQ_U64(test, view_table_module.state_bytes, 0);
}

static void t_refused_reads_and_edge_days(ctest_t *test) {
    unsigned char place[8] = {0};
    uint32_t bytes = 99u;
    bool accepted = false;
    table_test_reset();
    costs_month_input input = {.book = &table_test_book, .venue = &table_test_venue, .sales = &table_test_sales,
                               .first = TABLE_TEST_FIRST, .tonight = TABLE_TEST_FIRST + 5};
    view_table_sheet_read read = {.input = &input, .month = &table_test_month, .gaps = &table_test_gaps,
                                  .scratch = &table_test_scratch, .part = VIEW_TABLE_PART_NIGHTS};
    CHECK(test, !view_table_sheet_collect(NULL, place, sizeof place, &bytes) && bytes == 0u);
    read.part = 5u;
    bytes = 99u;
    CHECK(test, !view_table_sheet_collect(&read, place, sizeof place, &bytes) && bytes == 0u);
    read.part = VIEW_TABLE_PART_NIGHTS;
    input.first = TABLE_TEST_FIRST + 1;
    CHECK(test, !view_table_sheet_collect(&read, place, sizeof place, &bytes) && bytes == 0u);
    CHECK(test, table_test_collect(TABLE_TEST_FIRST, INT32_MIN, VIEW_TABLE_PART_NIGHTS, &accepted) == 0u && accepted);
}

static void big_table_lines(const char *line_name) {
    for (uint32_t col = 0; col < VIEW_TABLE_COLUMNS_MAX; col++) {
        uint32_t line = table_test_line(line_name, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
        for (int32_t offset = 0; offset < COSTS_MONTH_NIGHTS_CAP; offset++) {
            table_test_entry_add((table_test_entry){.line = line, .day = TABLE_TEST_FIRST + offset, .cents = 10000});
        }
    }
    for (uint32_t bill = 0; bill < COSTS_LINES_CAP - VIEW_TABLE_COLUMNS_MAX; bill++) {
        uint32_t line = table_test_line(line_name, MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
        table_test_rate(line, TABLE_TEST_SINCE, 50000, false);
    }
}

static void big_table_setup(void) {
    char line_name[MONEY_COSTS_NAME_MAX + 1];
    char event_name[MONEY_VENUE_TEXT + 1];
    table_test_reset();
    memset(line_name, 'L', MONEY_COSTS_NAME_MAX);
    line_name[MONEY_COSTS_NAME_MAX] = '\0';
    memset(event_name, 'E', MONEY_VENUE_TEXT);
    event_name[MONEY_VENUE_TEXT] = '\0';
    table_test_vat(1900u, 700u, MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR);
    big_table_lines(line_name);
    for (int32_t offset = 0; offset < COSTS_MONTH_NIGHTS_CAP; offset++) {
        table_test_sales_add(TABLE_TEST_FIRST + offset, 119000, 0);
        for (uint32_t idx = 0; idx < 3u; idx++) {
            table_test_event((uint8_t)(offset * 3 + (int32_t)idx + 1), TABLE_TEST_FIRST + offset, event_name, 0u);
        }
    }
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32);
}

static void t_largest_reply_fits(ctest_t *test) {
    bool accepted = false;
    big_table_setup();
    uint32_t nights_bytes = table_test_collect(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_NIGHTS, &accepted);
    CHECK(test, accepted && nights_bytes > 0u && nights_bytes <= ROWS_TAIL_MAX);
    uint32_t head_bytes = table_test_collect(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_HEAD, &accepted);
    CHECK(test, accepted && head_bytes > 0u && head_bytes <= ROWS_TAIL_MAX);
    uint32_t bills_bytes = table_test_collect(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_BILLS, &accepted);
    CHECK(test, accepted && bills_bytes > 0u && bills_bytes <= ROWS_TAIL_MAX);
    printf("largest table reply bytes nights=%u head=%u bills=%u\n", nights_bytes, head_bytes, bills_bytes);
}

static void t_came_in_shows_gross_without_sales_vat(ctest_t *test) {
    table_test_reset();
    table_test_event(1u, TABLE_TEST_FIRST, "NoVat", 0u);
    table_test_event(2u, TABLE_TEST_FIRST + 1, "Empty", 0u);
    table_test_sales_add(TABLE_TEST_FIRST, 50000, 12500);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2);
    const char *nights = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_NIGHTS);
    CHECK(test, table_test_says(nights, "\"name\":\"NoVat\",\"came_in_cents\":62500"));
    CHECK(test, table_test_says(nights, "\"name\":\"Empty\",\"came_in_cents\":null"));
}

static void t_estimated_bill_reports_gross_with_vat(ctest_t *test) {
    table_test_reset();
    uint32_t rent = table_test_line("Gas", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    table_test_rate(rent, TABLE_TEST_SINCE, 45000, true);
    table_test_book.rate[table_test_book.n_rates - 1u].said.vat = 2000u;
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32);
    const char *bills = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 32, VIEW_TABLE_PART_BILLS);
    CHECK(test, table_test_says(bills, "\"id\":\"bill-1\",\"name\":\"Gas\",\"known\":true,\"cost_cents\":37500,\"each_cents\":45000,"
                                       "\"missing\":true,\"estimated\":true,\"vat_known\":true"));
}

CTEST_SUITE("view_table_sheet",
            {"picture_writes_nights_oldest_first", t_picture_writes_nights_oldest_first},
            {"picture_writes_head_with_suggestion", t_picture_writes_head_with_suggestion},
            {"picture_writes_bills_missing_first", t_picture_writes_bills_missing_first},
            {"came_in_shows_gross_without_sales_vat", t_came_in_shows_gross_without_sales_vat},
            {"estimated_bill_reports_gross_with_vat", t_estimated_bill_reports_gross_with_vat},
            {"every_table_is_facts_about_pay", t_every_table_is_facts_about_pay},
            {"module_reads_handles_and_stores_nothing", t_module_reads_handles_and_stores_nothing},
            {"refused_reads_and_edge_days", t_refused_reads_and_edge_days},
            {"largest_reply_fits", t_largest_reply_fits})
