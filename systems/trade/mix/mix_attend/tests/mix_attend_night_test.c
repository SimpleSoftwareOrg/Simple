#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";

static attend_answer night_with(const char *category, const char *args) {
    if (!attend_reset(attend_night(category))) return (attend_answer){.text = ""};
    return attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, args);
}

static void t_the_category_rule_counts_paid_entries_per_price_and_comps(ctest_t *test) {
    attend_answer answer = night_with(entry_word, "{\"date\":\"2026-01-09\"}");
    CHECK(test, answer.replied);
    CHECK(test, !answer.is_error);
    CHECK_EQ_U64(test, answer.outputs, 1);
    CHECK_EQ_STR(test, answer.text,
                 "Attendance, night of 2026-01-09: 7 visitors (4 paid, 3 comps)\n"
                 "Entry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4: 3 products.\n"
                 "No price scheme: each ticket counts as 1 visitor.\n"
                 "Entry early at 6.00 EUR: 1 for 6.00 EUR\n"
                 "Entry early at 8.00 EUR: 2 for 16.00 EUR\n"
                 "Entry late at 10.00 EUR: 1 for 10.00 EUR\n"
                 "Other free lines: 1\n"
                 "Sales: income 60.50 EUR, bar 28.50 EUR, 6 receipts; per visitor income 8.64 EUR, bar 4.07 EUR, receipts 0.85\n");
}

static void t_any_group_named_exactly_so_makes_an_entry(ctest_t *test) {
    static const uint32_t last[] = {BEER, SPIRITS, 77, ENTRY_GROUP};
    static const uint32_t longer[] = {78};
    static const mix_kit_line tickets[] = {{"2002", 1000, 1000, 0}, {"2003", 1000, 500, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    kit_category(78, "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4 Hardline");
    kit_item_groups("2002", LATE, 4, last);
    kit_item_groups("2003", GUEST, 1, longer);
    attend_sell(&(attend_receipt){.receipt = 9, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_DOOR,
                                  .status = MIX_STATUS_NORMAL, .count = 2, .lines = tickets});
    CHECK(test, attend_reset(book));
    CHECK(test, strstr(attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}").text,
                       ": 1 visitor (1 paid, 0 comps)\n") != NULL);
}

static void t_an_hour_narrows_to_its_receipts(ctest_t *test) {
    attend_answer answer = night_with(entry_word, "{\"date\":\"2026-01-09\",\"hour\":23}");
    CHECK_EQ_STR(test, answer.text,
                 "Attendance, night of 2026-01-09, hour 23: 5 visitors (2 paid, 3 comps)\n"
                 "Entry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4: 3 products.\n"
                 "No price scheme: each ticket counts as 1 visitor.\n"
                 "Entry early at 6.00 EUR: 1 for 6.00 EUR\n"
                 "Entry late at 10.00 EUR: 1 for 10.00 EUR\n"
                 "Sales: income 31.00 EUR, bar 15.00 EUR, 4 receipts; per visitor income 6.20 EUR, bar 3.00 EUR, receipts 0.80\n");
}

static void t_an_explicit_list_adds_to_the_category(ctest_t *test) {
    mix_entries_set entries = {.pos_ids = {LATE, LAGER}, .count = 2};
    attend_answer answer;
    CHECK(test, attend_reset(attend_night(entry_word)));
    CHECK(test, attend_fold_entries(&entries, 5000));
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_READER, "{\"date\":\"2026-01-09\"}");
    CHECK_EQ_STR(test, answer.text,
                 "Attendance, night of 2026-01-09: 12 visitors (9 paid, 3 comps)\n"
                 "Entry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4 plus 2 set with set_sales_entries: 4 products.\n"
                 "No price scheme: each ticket counts as 1 visitor.\n"
                 "Entry early at 6.00 EUR: 1 for 6.00 EUR\n"
                 "Entry early at 8.00 EUR: 2 for 16.00 EUR\n"
                 "Entry late at 10.00 EUR: 1 for 10.00 EUR\n"
                 "Lager at 4.50 EUR: 5 for 22.50 EUR\n"
                 "Other free lines: 1\n"
                 "Sales: income 60.50 EUR, bar 28.50 EUR, 6 receipts; per visitor income 5.04 EUR, bar 2.37 EUR, receipts 0.50\n");
}

static void t_no_entry_product_is_said_plainly(ctest_t *test) {
    static const char no_entry[] = "\nNo entry product is known: no product is in the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4"
                                   ", and none set with set_sales_entries is in the menu.\n";
    mix_entries_set strangers = {.pos_ids = {999}, .count = 1};
    attend_answer answer = night_with("Entry", "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, no_entry) != NULL);
    CHECK(test, strstr(answer.text, ": 0 visitors (0 paid, 0 comps)\n") != NULL);
    CHECK(test, strstr(answer.text, "Other free lines: 4\n") != NULL);
    CHECK(test, strstr(answer.text, "6 receipts; no visitors\n") != NULL);
    CHECK(test, attend_reset(attend_night("Entry")));
    CHECK(test, attend_fold_entries(&strangers, 5000));
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_LOGGED, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, no_entry) != NULL);
}

static void t_a_night_without_sales_has_no_visitors(ctest_t *test) {
    attend_answer answer = night_with(entry_word, "{\"date\":\"2026-02-01\"}");
    CHECK_EQ_STR(test, answer.text,
                 "Attendance, night of 2026-02-01: 0 visitors (0 paid, 0 comps)\n"
                 "Entry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4: 3 products.\n"
                 "No price scheme: each ticket counts as 1 visitor.\n"
                 "Sales: income 0.00 EUR, bar 0.00 EUR, 0 receipts; no visitors\n");
}

static void t_lines_out_of_the_ring_are_counted(ctest_t *test) {
    mix_sales_book *book = attend_night(entry_word);
    attend_answer answer;
    book->lines_written += MIX_SALES_LINES;
    CHECK(test, attend_reset(book));
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, "Sales: income 0.00 EUR, bar 0.00 EUR, 6 receipts; no visitors\n"
                                    "Lines no longer kept for 6 receipts; the sums leave them out.\n") != NULL);
}

static void t_a_night_with_payments_only_says_so(ctest_t *test) {
    mix_sales_book *book = attend_menu(entry_word);
    kit_money_at(90, 500, 0);
    CHECK(test, attend_reset(book));
    CHECK(test, strstr(attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}").text,
                       "1 receipt has a payment but no lines read; not in these sums.\n") != NULL);
    CHECK(test, strstr(attend_ask(MIX_TOOL_NIGHTS, CALL_CALLER_PERSON, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-10\"}").text,
                       "No sales detail.\n1 receipt has a payment but no lines read; not in these sums.\n") != NULL);
}

static void t_a_receipt_discount_is_taken_off_the_income(ctest_t *test) {
    static const mix_kit_line round[] = {{"1001", 2000, 900, 0}, {"1002", 1000, 600, MIX_KEPT_VOID}};
    mix_sales_book *book = attend_menu(entry_word);
    attend_sell(&(attend_receipt){.receipt = 9, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_BAR,
                                  .status = MIX_STATUS_NORMAL, .count = 2, .lines = round});
    book->rows[0].total_cents = 450;
    CHECK(test, attend_reset(book));
    CHECK(test, strstr(attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}").text,
                       "Sales: income 4.50 EUR, bar 4.50 EUR, 1 receipt; no visitors\n"
                       "Discounts: 4.50 EUR, already taken off the income.\n") != NULL);
}

static void t_a_part_quantity_shows_two_places(ctest_t *test) {
    static const mix_kit_line half[] = {{"2002", 500, 500, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    attend_answer answer;
    attend_sell(&(attend_receipt){.receipt = 7, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_DOOR,
                                  .status = MIX_STATUS_NORMAL, .count = 1, .lines = half});
    CHECK(test, attend_reset(book));
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, ": 0.50 visitors (0.50 paid, 0 comps)\n") != NULL);
    CHECK(test, strstr(answer.text, "Entry late at 10.00 EUR: 0.50 for 5.00 EUR\n") != NULL);
    CHECK(test, strstr(answer.text, "per visitor income 10.00 EUR, bar 0.00 EUR, receipts 2.00\n") != NULL);
}

CTEST_SUITE("mix_attend_night",
            {"the_category_rule_counts_paid_entries_per_price_and_comps", t_the_category_rule_counts_paid_entries_per_price_and_comps},
            {"any_group_named_exactly_so_makes_an_entry", t_any_group_named_exactly_so_makes_an_entry},
            {"an_hour_narrows_to_its_receipts", t_an_hour_narrows_to_its_receipts},
            {"an_explicit_list_adds_to_the_category", t_an_explicit_list_adds_to_the_category},
            {"no_entry_product_is_said_plainly", t_no_entry_product_is_said_plainly},
            {"a_night_without_sales_has_no_visitors", t_a_night_without_sales_has_no_visitors},
            {"lines_out_of_the_ring_are_counted", t_lines_out_of_the_ring_are_counted},
            {"a_night_with_payments_only_says_so", t_a_night_with_payments_only_says_so},
            {"a_receipt_discount_is_taken_off_the_income", t_a_receipt_discount_is_taken_off_the_income},
            {"a_part_quantity_shows_two_places", t_a_part_quantity_shows_two_places})
