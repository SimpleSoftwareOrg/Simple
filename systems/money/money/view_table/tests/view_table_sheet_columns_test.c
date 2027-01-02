#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_table/tests/view_table_sheet_kit.h"
#include "systems/money/money/view_table/view_table_sheet.h"

static void check_head_names_and_units(ctest_t *test, const char *head) {
    CHECK(test, table_test_says(head, "\"name_1\":\"MissTwo\"") && table_test_says(head, "\"name_2\":\"MissOne\""));
    CHECK(test, table_test_says(head, "\"name_3\":\"Big\"") && table_test_says(head, "\"name_4\":\"Small\""));
    CHECK(test, table_test_says(head, "\"unit_1\":\"money\"") && table_test_says(head, "\"unit_2\":\"money\""));
    CHECK(test, table_test_says(head, "\"unit_3\":\"money\"") && table_test_says(head, "\"unit_4\":\"money\""));
}

static void check_head_missing(ctest_t *test, const char *head) {
    CHECK(test, table_test_says(head, "\"missing_1\":2"));
    CHECK(test, table_test_says(head, "\"missing_2\":1"));
    CHECK(test, table_test_says(head, "\"missing_3\":0"));
    CHECK(test, table_test_says(head, "\"missing_4\":0"));
}

static void t_missing_lines_come_first_then_by_cost(ctest_t *test) {
    table_test_reset();
    uint32_t big = table_test_line("Big", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t small = table_test_line("Small", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t miss_one = table_test_line("MissOne", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t miss_two = table_test_line("MissTwo", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    table_test_position(miss_one, 1u);
    table_test_position(miss_two, 2u);
    for (int32_t day = 0; day < 3; day++) {
        table_test_event((uint8_t)(day + 1), TABLE_TEST_FIRST + day, "Gig", 0u);
        table_test_entry_add((table_test_entry){.line = big, .day = TABLE_TEST_FIRST + day, .event = 0u, .cents = 90000});
        table_test_entry_add((table_test_entry){.line = small, .day = TABLE_TEST_FIRST + day, .event = 0u, .cents = 1000});
    }
    table_test_entry_add((table_test_entry){.line = miss_one, .day = TABLE_TEST_FIRST, .event = 0u, .cents = 500});
    table_test_entry_add((table_test_entry){.line = miss_one, .day = TABLE_TEST_FIRST + 1, .event = 0u, .cents = 500});
    table_test_entry_add((table_test_entry){.line = miss_two, .day = TABLE_TEST_FIRST, .event = 0u, .cents = 500});
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 4);
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 4, VIEW_TABLE_PART_HEAD);
    check_head_names_and_units(test, head);
    check_head_missing(test, head);
}

static void t_left_out_count_and_missing_never_dropped(ctest_t *test) {
    char label[16];
    table_test_reset();
    table_test_event(1u, TABLE_TEST_FIRST, "One", 0u);
    table_test_event(2u, TABLE_TEST_FIRST + 1, "Two", 0u);
    for (uint32_t idx = 0; idx < 6u; idx++) {
        (void)snprintf(label, sizeof label, "Full%u", idx);
        uint32_t line = table_test_line(label, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
        table_test_entry_add((table_test_entry){.line = line, .day = TABLE_TEST_FIRST, .event = 0u, .cents = (int64_t)(10000 + idx * 1000)});
        table_test_entry_add((table_test_entry){.line = line, .day = TABLE_TEST_FIRST + 1, .event = 0u, .cents = (int64_t)(10000 + idx * 1000)});
    }
    for (uint32_t idx = 0; idx < 3u; idx++) {
        (void)snprintf(label, sizeof label, "Gap%u", idx);
        uint32_t line = table_test_line(label, MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
        table_test_position(line, (uint8_t)(idx + 1u));
    }
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 3);
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 3, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head, "\"left_out_count\":4"));
    CHECK(test, table_test_says(head, "\"name_1\":\"Gap0\"") && table_test_says(head, "\"name_3\":\"Gap2\""));
    CHECK(test, table_test_says(head, "\"name_4\":\"Full5\"") && table_test_says(head, "\"name_5\":\"Full4\""));
    CHECK(test, !table_test_says(head, "\"Full0\"") && !table_test_says(head, "\"Full3\""));
}

static void t_tonight_cancelled_and_below_excluded(ctest_t *test) {
    table_test_reset();
    uint32_t nightly = table_test_line("Sound", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t invest = table_test_line("Mixer", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    table_test_event(1u, TABLE_TEST_FIRST, "Past", 0u);
    table_test_event(2u, TABLE_TEST_FIRST + 1, "Gone", 0u);
    table_test_event_cancel(2u);
    table_test_event(3u, TABLE_TEST_FIRST + 2, "Tonight", 0u);
    table_test_sales_add(TABLE_TEST_FIRST + 1, 50000, 0);
    table_test_entry_add((table_test_entry){.line = nightly, .day = TABLE_TEST_FIRST, .event = 0u, .cents = 15000});
    table_test_entry_add((table_test_entry){.line = invest, .day = TABLE_TEST_FIRST, .event = 0u, .cents = 99000});
    table_test_entry_add((table_test_entry){.line = nightly, .day = TABLE_TEST_FIRST + 2, .event = 0u, .cents = 25000});
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2);
    const char *nights = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_NIGHTS);
    CHECK(test, table_test_says(nights, "\"id\":\"2027-01-01-") && !table_test_says(nights, "\"id\":\"2027-01-02-"));
    CHECK(test, !table_test_says(nights, "\"id\":\"2027-01-03-") && table_test_says(nights, "\"came_in_cents\":null"));
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_HEAD);
    CHECK(test, !table_test_says(head, "\"Mixer\"") && table_test_says(head, "\"left_out_count\":0"));
}

static void t_missing_line_with_no_row_is_neither_when_absent(ctest_t *test) {
    table_test_reset();
    uint32_t bar = table_test_line("Bar", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t once = table_test_line("Special", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_ONCE);
    table_test_event(1u, TABLE_TEST_FIRST, "Day1", 0u);
    table_test_event(2u, TABLE_TEST_FIRST + 1, "Day2", 0u);
    table_test_entry_add((table_test_entry){.line = bar, .day = TABLE_TEST_FIRST, .event = 0u, .cents = 10000});
    table_test_entry_add((table_test_entry){.line = bar, .day = TABLE_TEST_FIRST + 1, .event = 0u, .cents = 10000});
    table_test_entry_add((table_test_entry){.line = once, .day = TABLE_TEST_FIRST + 1, .event = 0u, .cents = 5000});
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 3);
    const char *nights = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 3, VIEW_TABLE_PART_NIGHTS);
    CHECK(test, table_test_says(nights, "\"id\":\"2027-01-01-") &&
                table_test_says(nights, "\"day\":\"2027-01-01\",\"name\":\"Day1\","
                                        "\"cost_1_cents\":10000,\"missing_1\":false,\"missing_2\":false,\"came_in_cents\":null,\"cost_2_cents\":null"));
    CHECK(test, table_test_says(nights, "\"id\":\"2027-01-02-") &&
                table_test_says(nights, "\"day\":\"2027-01-02\",\"name\":\"Day2\","
                                        "\"cost_1_cents\":10000,\"missing_1\":false,\"cost_2_cents\":5000,\"missing_2\":false,\"came_in_cents\":null"));
}

static void copy_night_cursor(const char *json, const char *day_prefix, char out[VIEW_TABLE_HEAD_ID_BYTES]) {
    const char *found = strstr(json, day_prefix);
    memset(out, 0, VIEW_TABLE_HEAD_ID_BYTES);
    if (found == NULL) return;
    found += 6;
    if (strlen(found) < VIEW_TABLE_HEAD_ID_BYTES - 1u) return;
    memcpy(out, found, VIEW_TABLE_HEAD_ID_BYTES - 1u);
}

static void make_night_cursor(const char *head_json, const char *day_text, char out[VIEW_TABLE_HEAD_ID_BYTES]) {
    const char *found = strstr(head_json, "\"id\":\"2027-01-01-");
    memset(out, 0, VIEW_TABLE_HEAD_ID_BYTES);
    if (found == NULL) return;
    found += strlen("\"id\":\"") + WORDS_DATE_BYTES;
    memcpy(out, day_text, WORDS_DATE_BYTES);
    memcpy(out + WORDS_DATE_BYTES, found, VIEW_TABLE_HEAD_ID_BYTES - 1u - WORDS_DATE_BYTES);
}

static void stage_twenty_five_nights(void) {
    uint32_t line = table_test_line("Door", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    table_test_position(line, 1u);
    for (int32_t day = 0; day < 25; day++) {
        table_test_event((uint8_t)(day + 1), TABLE_TEST_FIRST + day, "Gig", 0u);
        if (day != 22 && day != 24) table_test_entry_add((table_test_entry){.line = line, .day = TABLE_TEST_FIRST + day, .cents = 1000});
    }
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 26);
}

static void t_nights_page_puts_gaps_first_and_continues(ctest_t *test) {
    char cursor_ten[VIEW_TABLE_HEAD_ID_BYTES];
    char cursor_end[VIEW_TABLE_HEAD_ID_BYTES];
    table_test_reset();
    stage_twenty_five_nights();
    const char *first_page = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 26, VIEW_TABLE_PART_NIGHTS);
    const char *gap_one = strstr(first_page, "\"id\":\"2027-01-23-");
    const char *gap_two = strstr(first_page, "\"id\":\"2027-01-25-");
    const char *ok_first = strstr(first_page, "\"id\":\"2027-01-01-");
    CHECK(test, gap_one != NULL && gap_two != NULL && ok_first != NULL && gap_one < gap_two && gap_two < ok_first);
    copy_night_cursor(first_page, "\"id\":\"2027-01-10-", cursor_ten);
    copy_night_cursor(first_page, "\"id\":\"2027-01-25-", cursor_end);
    const char *second_page = table_test_written_after(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 26, VIEW_TABLE_PART_NIGHTS,
                                                       core_str_from_cstr(cursor_ten));
    CHECK(test, table_test_says(second_page, "\"id\":\"2027-01-11-") && table_test_says(second_page, "\"id\":\"2027-01-22-"));
    CHECK(test, !table_test_says(second_page, "\"id\":\"2027-01-10-") && !table_test_says(second_page, "\"id\":\"2027-01-24-"));
    costs_month_input input = {.book = &table_test_book, .venue = &table_test_venue, .sales = &table_test_sales,
                               .first = TABLE_TEST_FIRST, .tonight = TABLE_TEST_FIRST + 26};
    view_table_sheet_read read = {.input = &input, .month = &table_test_month, .gaps = &table_test_gaps,
                                  .scratch = &table_test_scratch, .part = VIEW_TABLE_PART_NIGHTS};
    CHECK_EQ_U64(test, view_table_sheet_before(&read, core_str_from_cstr(cursor_end)), 2u);
    CHECK_EQ_U64(test, view_table_sheet_before(&read, core_str_from_cstr("2027-01-25")), 0u);
    make_night_cursor(first_page, "2027-01-99", cursor_end);
    CHECK_EQ_U64(test, view_table_sheet_before(&read, core_str_from_cstr(cursor_end)), 0u);
}

static void t_unsafe_amounts_stay_unknown(ctest_t *test) {
    table_test_reset();
    uint32_t bill = table_test_line("Huge", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    table_test_month.n_rows = 1u;
    table_test_month.row[0] = (costs_night_row){.line = bill, .known = true, .cents = 9007199254740992};
    const char *bills = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_BILLS);
    CHECK(test, table_test_says(bills, "\"known\":true") && table_test_says(bills, "\"cost_cents\":null"));
    table_test_month.row[0].cents = -9007199254740992;
    bills = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_BILLS);
    CHECK(test, table_test_says(bills, "\"known\":true") && table_test_says(bills, "\"cost_cents\":null"));
}

static void t_split_suggestion_reports_part_nights_and_sum(ctest_t *test) {
    table_test_reset();
    uint32_t clean = table_test_line("Cleaning", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    table_test_rate(clean, TABLE_TEST_FIRST + 30, 1000, false);
    table_test_usual(clean, TABLE_TEST_FIRST + 30, 16u);
    for (uint32_t day = 0; day < 30u; day++) {
        table_test_event((uint8_t)(day + 1u), TABLE_TEST_FIRST + (int32_t)day, "Night", 1u);
    }
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 31);
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 31, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head, "\"left_out_count\":0,\"miss_nights\":30,\"more_bills\":0,"));
    CHECK(test, table_test_says(head, "\"missing_1\":30,"));
    const char *sugs = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 31, VIEW_TABLE_PART_SUGS);
    CHECK(test, table_test_says(sugs, "[{\"id\":\"line-1\",\"name\":\"Cleaning\",\"month_day\":\"2027-01-01\","
                                      "\"gap\":\"line-1\",\"each_cents\":4000,\"together_cents\":96000,\"nights_count\":24,"
                                      "\"per\":\"night\",\"entries_count\":24},{\"id\":\"line-1-25\",\"name\":\"Cleaning\","
                                      "\"month_day\":\"2027-01-01\",\"gap\":\"line-1-25\",\"each_cents\":4000,"
                                      "\"together_cents\":24000,\"nights_count\":6,\"per\":\"night\",\"entries_count\":6}]"));
}

static void t_together_cents_counts_entries_not_nights(ctest_t *test) {
    table_test_reset();
    uint32_t ushers = table_test_line("Ushers", MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    table_test_rate(ushers, TABLE_TEST_FIRST + 5, 5000, false);
    table_test_usual(ushers, TABLE_TEST_FIRST + 5, 8u);
    table_test_event(1u, TABLE_TEST_FIRST, "Early", 1u);
    table_test_event(2u, TABLE_TEST_FIRST, "Late", 1u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2);
    const char *sugs = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_SUGS);
    CHECK(test, table_test_says(sugs, "\"each_cents\":10000,\"together_cents\":20000,\"nights_count\":1,"
                                      "\"per\":\"event\",\"entries_count\":2"));
}

static void t_priced_column_keeps_unit_unpriced_uses_money(ctest_t *test) {
    table_test_reset();
    uint32_t priced = table_test_line("Priced", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    uint32_t unpriced = table_test_line("NoRate", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    table_test_position(priced, 1u);
    table_test_rate(priced, TABLE_TEST_FIRST, 5000, false);
    table_test_position(unpriced, 2u);
    table_test_event(1u, TABLE_TEST_FIRST, "Gig", 0u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2);
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head, "\"name_1\":\"Priced\"") && table_test_says(head, "\"unit_1\":\"people\"") &&
                table_test_says(head, "\"missing_1\":1"));
    CHECK(test, table_test_says(head, "\"name_2\":\"NoRate\"") && table_test_says(head, "\"unit_2\":\"money\"") &&
                table_test_says(head, "\"missing_2\":1"));
}

CTEST_SUITE("view_table_sheet_columns",
            {"missing_lines_come_first_then_by_cost", t_missing_lines_come_first_then_by_cost},
            {"left_out_count_and_missing_never_dropped", t_left_out_count_and_missing_never_dropped},
            {"tonight_cancelled_and_below_excluded", t_tonight_cancelled_and_below_excluded},
            {"missing_line_with_no_row_is_neither_when_absent", t_missing_line_with_no_row_is_neither_when_absent},
            {"nights_page_puts_gaps_first_and_continues", t_nights_page_puts_gaps_first_and_continues},
            {"unsafe_amounts_stay_unknown", t_unsafe_amounts_stay_unknown},
            {"split_suggestion_reports_part_nights_and_sum", t_split_suggestion_reports_part_nights_and_sum},
            {"together_cents_counts_entries_not_nights", t_together_cents_counts_entries_not_nights},
            {"priced_column_keeps_unit_unpriced_uses_money", t_priced_column_keeps_unit_unpriced_uses_money})
