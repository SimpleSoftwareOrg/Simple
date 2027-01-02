#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_table/tests/view_table_sheet_kit.h"
#include "systems/money/money/view_table/view_table_sheet.h"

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
    CHECK(test, table_test_says(head, "\"place\":1,\"name\":\"MissTwo\",\"unit\":\"money\",\"missing_count\":2"));
    CHECK(test, table_test_says(head, "\"place\":2,\"name\":\"MissOne\",\"unit\":\"money\",\"missing_count\":1"));
    CHECK(test, table_test_says(head, "\"place\":3,\"name\":\"Big\",\"unit\":\"money\",\"missing_count\":0"));
    CHECK(test, table_test_says(head, "\"place\":4,\"name\":\"Small\",\"unit\":\"money\",\"missing_count\":0"));
}

static void t_left_out_count_and_missing_never_dropped(ctest_t *test) {
    char label[16];
    table_test_reset();
    table_test_event(1u, TABLE_TEST_FIRST, "One", 0u);
    table_test_event(2u, TABLE_TEST_FIRST + 1, "Two", 0u);
    for (uint32_t idx = 0; idx < 9u; idx++) {
        (void)snprintf(label, sizeof label, "Full%u", idx);
        uint32_t line = table_test_line(label, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
        table_test_entry_add((table_test_entry){.line = line, .day = TABLE_TEST_FIRST, .event = 0u, .cents = (int64_t)(10000 + idx * 1000)});
        table_test_entry_add((table_test_entry){.line = line, .day = TABLE_TEST_FIRST + 1, .event = 0u, .cents = (int64_t)(10000 + idx * 1000)});
    }
    for (uint32_t idx = 0; idx < 4u; idx++) {
        (void)snprintf(label, sizeof label, "Gap%u", idx);
        uint32_t line = table_test_line(label, MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
        table_test_position(line, (uint8_t)(idx + 1u));
    }
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 3);
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 3, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head, "\"left_out_count\":3"));
    CHECK(test, table_test_says(head, "\"place\":1,\"name\":\"Gap0\"") && table_test_says(head, "\"place\":4,\"name\":\"Gap3\""));
    CHECK(test, table_test_says(head, "\"place\":5,\"name\":\"Full8\"") && table_test_says(head, "\"place\":10,\"name\":\"Full3\""));
    CHECK(test, !table_test_says(head, "\"name\":\"Full0\"") && !table_test_says(head, "\"name\":\"Full2\""));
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
    CHECK(test, table_test_says(nights, "\"id\":\"2027-01-01\"") && !table_test_says(nights, "\"id\":\"2027-01-02\""));
    CHECK(test, !table_test_says(nights, "\"id\":\"2027-01-03\"") && table_test_says(nights, "\"came_in_cents\":null"));
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_HEAD);
    CHECK(test, !table_test_says(head, "\"name\":\"Mixer\"") && table_test_says(head, "\"left_out_count\":0"));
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
    CHECK(test, table_test_says(nights, "\"id\":\"2027-01-01\",\"day\":\"2027-01-01\",\"name\":\"Day1\",\"known_1\":true,\"cost_1_cents\":10000,"
                                        "\"missing_1\":false,\"known_2\":false,\"missing_2\":false"));
    CHECK(test, table_test_says(nights, "\"id\":\"2027-01-02\",\"day\":\"2027-01-02\",\"name\":\"Day2\",\"known_1\":true,\"cost_1_cents\":10000,"
                                        "\"missing_1\":false,\"known_2\":true,\"cost_2_cents\":5000,\"missing_2\":false"));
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
    CHECK(test, table_test_says(head, "\"missing_count\":30,\"left_out_count\":0,\"gap\":\"line-1\","
                                      "\"each_cents\":4000,\"together_cents\":96000,\"nights_count\":24,\"vat_known\":true"));
}

static void t_together_cents_counts_entries_not_nights(ctest_t *test) {
    table_test_reset();
    uint32_t ushers = table_test_line("Ushers", MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    table_test_rate(ushers, TABLE_TEST_FIRST + 5, 5000, false);
    table_test_usual(ushers, TABLE_TEST_FIRST + 5, 8u);
    table_test_event(1u, TABLE_TEST_FIRST, "Early", 1u);
    table_test_event(2u, TABLE_TEST_FIRST, "Late", 1u);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2);
    const char *head = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 2, VIEW_TABLE_PART_HEAD);
    CHECK(test, table_test_says(head, "\"each_cents\":10000,\"together_cents\":20000,\"nights_count\":1"));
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
    CHECK(test, table_test_says(head, "\"name\":\"Priced\",\"unit\":\"people\",\"missing_count\":1"));
    CHECK(test, table_test_says(head, "\"name\":\"NoRate\",\"unit\":\"money\",\"missing_count\":1"));
}

CTEST_SUITE("view_table_sheet_columns",
            {"missing_lines_come_first_then_by_cost", t_missing_lines_come_first_then_by_cost},
            {"left_out_count_and_missing_never_dropped", t_left_out_count_and_missing_never_dropped},
            {"tonight_cancelled_and_below_excluded", t_tonight_cancelled_and_below_excluded},
            {"missing_line_with_no_row_is_neither_when_absent", t_missing_line_with_no_row_is_neither_when_absent},
            {"unsafe_amounts_stay_unknown", t_unsafe_amounts_stay_unknown},
            {"split_suggestion_reports_part_nights_and_sum", t_split_suggestion_reports_part_nights_and_sum},
            {"together_cents_counts_entries_not_nights", t_together_cents_counts_entries_not_nights},
            {"priced_column_keeps_unit_unpriced_uses_money", t_priced_column_keeps_unit_unpriced_uses_money})
