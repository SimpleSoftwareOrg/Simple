#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_lines/tests/icash_lines_doc.h"

typedef struct value_case {
    const char *quantity;
    const char *price;
    int64_t quantity_milli;
    int64_t unit_cents;
    int64_t line_cents;
} value_case;

static icash_lines_receipt receipt;

static const value_case kept_values[] = {
    {"'0.0005'", "'1'", 1, 100, 0},
    {"'0.000499'", "'1'", 0, 100, 0},
    {"'-0.0005'", "'1'", -1, 100, -0},
    {"'1'", "'4.995'", 1000, 500, 500},
    {"'1'", "'4.994999'", 1000, 499, 499},
    {"'1'", "'-0.005'", 1000, -1, -1},
    {"'3'", "'0.333333'", 3000, 33, 100},
    {"'0.5'", "'0.01'", 500, 1, 1},
    {"'-0.5'", "'0.01'", -500, 1, -1},
    {"'0.333333'", "'0.333333'", 333, 33, 11},
    {"'12.345678'", "'98.765432'", 12346, 9877, 121933},
    {"'999.5'", "'-0.015'", 999500, -2, -1499},
    {"2", "4.75", 2000, 475, 950},
    {"'007'", "'0'", 7000, 0, 0},
    {"'1000'", "'1'", 1000000, 100, 100000},
    {"'-1000'", "'1'", -1000000, 100, -100000},
    {"'1000.0004'", "'0'", 1000000, 0, 0},
    {"'1'", "'1000000'", 1000, 100000000, 100000000},
    {"'1'", "'-1000000.004999'", 1000, -100000000, -100000000},
    {"'100'", "'100000'", 100000, 10000000, 1000000000},
    {"'-100'", "'100000'", -100000, 10000000, -1000000000},
};

static const value_case refused_values[] = {
    {"'1000.001'", "'0'", 0, 0, 0},       {"'-1000.001'", "'0'", 0, 0, 0},     {"'1000.0005'", "'0'", 0, 0, 0},
    {"'1'", "'1000000.01'", 0, 0, 0},     {"'1'", "'-1000000.005'", 0, 0, 0},  {"'100'", "'100000.0001'", 0, 0, 0},
    {"'-100'", "'100000.0001'", 0, 0, 0}, {"'1000'", "'1000000'", 0, 0, 0},    {"'1.'", "'1'", 0, 0, 0},
    {"'1'", "'-'", 0, 0, 0},              {"'1'", "'1.1234567'", 0, 0, 0},     {"'9999999999999'", "'0'", 0, 0, 0},
};

static icash_lines_rc parse_line(const char *quantity, const char *price) {
    doc_receipt head = doc_plain_receipt();
    doc_line line = {"'NORMAL'", "'1001'", quantity, price};
    doc_whole(&head, &line, 1);
    return doc_parse(&receipt);
}

static bool kept_as(const value_case *expected) {
    const icash_lines_line *line = &receipt.lines[0];
    if (parse_line(expected->quantity, expected->price) != ICASH_LINES_OK) return false;
    return line->quantity_milli == expected->quantity_milli && line->unit_cents == expected->unit_cents &&
           line->line_cents == expected->line_cents;
}

static void t_values_round_half_away_and_multiply_exactly(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof kept_values / sizeof kept_values[0]; index++) {
        CHECK(test, kept_as(&kept_values[index]));
    }
}

static void t_values_past_a_limit_or_out_of_form_are_bad(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof refused_values / sizeof refused_values[0]; index++) {
        const value_case *refused = &refused_values[index];
        CHECK(test, parse_line(refused->quantity, refused->price) == ICASH_LINES_BAD_ANSWER && doc_all_zero(&receipt));
    }
}

static icash_lines_rc parse_total(const char *price) {
    doc_receipt head = doc_plain_receipt();
    head.price = price;
    doc_whole(&head, NULL, 0);
    return doc_parse(&receipt);
}

static void t_the_receipt_total_has_its_limit(ctest_t *test) {
    CHECK_EQ_I64(test, parse_total("'10000000'"), 0);
    CHECK_EQ_I64(test, receipt.total_cents, 1000000000);
    CHECK_EQ_I64(test, parse_total("'-10000000.004999'"), 0);
    CHECK_EQ_I64(test, receipt.total_cents, -1000000000);
    CHECK_EQ_I64(test, parse_total("'10000000.01'"), 1);
    CHECK_EQ_I64(test, parse_total("'-10000000.005'"), 1);
    CHECK_EQ_I64(test, parse_total("'0.125'"), 0);
    CHECK_EQ_I64(test, receipt.total_cents, 13);
}

static icash_lines_rc parse_inventory(const char *inventory) {
    doc_receipt head = doc_plain_receipt();
    doc_line line = {"'NORMAL'", inventory, "'1'", "'1'"};
    doc_whole(&head, &line, 1);
    return doc_parse(&receipt);
}

static void t_an_inventory_number_holds_one_to_nineteen_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, parse_inventory("'1234567890123456789'"), 0);
    CHECK_EQ_MEM(test, receipt.lines[0].inventory, 20, "1234567890123456789", 20);
    CHECK_EQ_I64(test, parse_inventory("'12345678901234567890'"), 1);
    CHECK_EQ_I64(test, parse_inventory("'7'"), 0);
    CHECK_EQ_MEM(test, receipt.lines[0].inventory, 2, "7", 2);
    CHECK_EQ_I64(test, parse_inventory("'Тест-1'"), 0);
    CHECK_EQ_I64(test, parse_inventory("''"), 1);
}

static void t_a_body_of_sixty_four_kib_is_read_and_one_byte_more_is_refused(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    doc_whole(&head, NULL, 0);
    doc_pad_to(65536);
    CHECK_EQ_U64(test, doc_bytes(), 65536);
    CHECK_EQ_I64(test, doc_parse(&receipt), 0);
    CHECK_EQ_U64(test, receipt.operation, 5001);
    doc_pad_to(65537);
    CHECK_EQ_I64(test, doc_parse(&receipt), 3);
    CHECK(test, doc_all_zero(&receipt));
}

static void t_missing_arguments_are_argument_errors(ctest_t *test) {
    CHECK_EQ_I64(test, icash_lines_parse(doc_body(), 1, NULL), 3);
    memset(&receipt, 0x5A, sizeof receipt);
    CHECK_EQ_I64(test, icash_lines_parse(NULL, 1, &receipt), 3);
    CHECK(test, doc_all_zero(&receipt));
    memset(&receipt, 0x5A, sizeof receipt);
    CHECK_EQ_I64(test, icash_lines_parse(NULL, 0, &receipt), 1);
    CHECK(test, doc_all_zero(&receipt));
}

static void t_the_count_is_capped(ctest_t *test) {
    memset(&receipt, 0, sizeof receipt);
    CHECK_EQ_U64(test, icash_lines_count(NULL), 0);
    receipt.count = ICASH_LINES_MAX - 1;
    CHECK_EQ_U64(test, icash_lines_count(&receipt), ICASH_LINES_MAX - 1);
    receipt.count = ICASH_LINES_MAX;
    CHECK_EQ_U64(test, icash_lines_count(&receipt), ICASH_LINES_MAX);
    receipt.count = ICASH_LINES_MAX + 1;
    CHECK_EQ_U64(test, icash_lines_count(&receipt), ICASH_LINES_MAX);
    receipt.count = UINT16_MAX;
    CHECK_EQ_U64(test, icash_lines_count(&receipt), ICASH_LINES_MAX);
}

static int64_t complete_of(const char *text) {
    doc_receipt head = doc_plain_receipt();
    head.complete = text;
    doc_whole(&head, NULL, 0);
    return doc_parse(&receipt) == ICASH_LINES_OK ? receipt.complete_utc : -1;
}

static void t_the_complete_time_is_venue_local_with_summer_time(ctest_t *test) {
    CHECK_EQ_I64(test, complete_of("'2025-12-05 22:00:00'"), 1764964800);
    CHECK_EQ_I64(test, complete_of("'2025-07-01 12:00:00'"), 1751360400);
    CHECK_EQ_I64(test, complete_of("'2025-07-01 24:00:00'"), -1);
    CHECK_EQ_I64(test, complete_of("'2025-07-01 12:60:00'"), -1);
    CHECK_EQ_I64(test, complete_of("'2025-07-01 12:00:60'"), -1);
    CHECK_EQ_I64(test, complete_of("'2025-07-01 12:00'"), -1);
    CHECK_EQ_I64(test, complete_of("1751360400"), -1);
}

static void t_a_long_member_the_parser_does_not_read_is_skipped(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    doc_line line = doc_plain_line();
    doc_receipt_open(&head);
    doc_put(",'OperationComment':'");
    for (uint32_t index = 0; index < 64; index++) doc_put("0123456789");
    doc_put("'");
    doc_put_lines(&line, 1);
    doc_receipt_close();
    CHECK_EQ_I64(test, doc_parse(&receipt), 0);
    CHECK_EQ_I64(test, receipt.lines[0].line_cents, 950);
}

CTEST_SUITE("icash_lines_values",
            {"values_round_half_away_and_multiply_exactly", t_values_round_half_away_and_multiply_exactly},
            {"values_past_a_limit_or_out_of_form_are_bad", t_values_past_a_limit_or_out_of_form_are_bad},
            {"the_receipt_total_has_its_limit", t_the_receipt_total_has_its_limit},
            {"an_inventory_number_holds_one_to_nineteen_bytes", t_an_inventory_number_holds_one_to_nineteen_bytes},
            {"a_body_of_sixty_four_kib_is_read_and_one_byte_more_is_refused",
             t_a_body_of_sixty_four_kib_is_read_and_one_byte_more_is_refused},
            {"missing_arguments_are_argument_errors", t_missing_arguments_are_argument_errors},
            {"the_count_is_capped", t_the_count_is_capped},
            {"the_complete_time_is_venue_local_with_summer_time", t_the_complete_time_is_venue_local_with_summer_time},
            {"a_long_member_the_parser_does_not_read_is_skipped", t_a_long_member_the_parser_does_not_read_is_skipped})
