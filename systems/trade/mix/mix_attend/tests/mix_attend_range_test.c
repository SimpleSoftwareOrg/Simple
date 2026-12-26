#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";

static attend_answer nights(const char *args) {
    if (!attend_reset(attend_night(entry_word))) return (attend_answer){.text = ""};
    return attend_ask(MIX_TOOL_NIGHTS, CALL_CALLER_PERSON, args);
}

static void t_each_night_with_sales_has_a_line_and_the_range_a_total(ctest_t *test) {
    attend_answer answer = nights("{\"from_date\":\"2026-01-08\",\"to_date\":\"2026-01-12\"}");
    CHECK(test, answer.replied);
    CHECK(test, !answer.is_error);
    CHECK_EQ_STR(test, answer.text,
                 "Attendance per night, nights 2026-01-08 to 2026-01-12\n"
                 "Entry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4: 3 products.\n"
                 "2026-01-09: 7 visitors (4 paid, 3 comps); income 60.50 EUR, bar 28.50 EUR, 6 receipts; "
                 "per visitor income 8.64 EUR, bar 4.07 EUR\n"
                 "2026-01-10: 1 visitor (1 paid, 0 comps); income 22.00 EUR, bar 12.00 EUR, 2 receipts; "
                 "per visitor income 22.00 EUR, bar 12.00 EUR\n"
                 "2026-01-11: 0 visitors (0 paid, 0 comps); income 4.50 EUR, bar 4.50 EUR, 1 receipt; no visitors\n"
                 "Total: 8 visitors (5 paid, 3 comps); income 87.00 EUR, bar 45.00 EUR, 9 receipts; "
                 "per visitor income 10.87 EUR, bar 5.62 EUR\n"
                 "Nights with no price scheme, each ticket 1 visitor: 2\n");
}

static void t_one_night_is_a_range_of_one(ctest_t *test) {
    attend_answer answer = nights("{\"from_date\":\"2026-01-10\",\"to_date\":\"2026-01-10\"}");
    CHECK_EQ_STR(test, answer.text,
                 "Attendance per night, night of 2026-01-10\n"
                 "Entry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4: 3 products.\n"
                 "2026-01-10: 1 visitor (1 paid, 0 comps); income 22.00 EUR, bar 12.00 EUR, 2 receipts; "
                 "per visitor income 22.00 EUR, bar 12.00 EUR\n"
                 "Total: 1 visitor (1 paid, 0 comps); income 22.00 EUR, bar 12.00 EUR, 2 receipts; "
                 "per visitor income 22.00 EUR, bar 12.00 EUR\n"
                 "Nights with no price scheme, each ticket 1 visitor: 1\n");
}

static void t_a_range_without_sales_says_so(ctest_t *test) {
    attend_answer answer = nights("{\"from_date\":\"2026-02-01\",\"to_date\":\"2026-02-03\"}");
    CHECK_EQ_STR(test, answer.text,
                 "Attendance per night, nights 2026-02-01 to 2026-02-03\n"
                 "Entry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4: 3 products.\n"
                 "No sales.\n");
}

static void t_62_nights_pass_and_63_are_refused(ctest_t *test) {
    attend_answer answer = nights("{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-03\"}");
    CHECK(test, !answer.is_error);
    CHECK(test, strstr(answer.text, "Attendance per night, nights 2026-01-01 to 2026-03-03\n") == answer.text);
    CHECK(test, strstr(answer.text, "Total: 8 visitors") != NULL);
    answer = nights("{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-04\"}");
    CHECK(test, answer.is_error);
    CHECK_EQ_STR(test, answer.text, "Failed: from_date and to_date: at most 62 nights.");
}

static void t_lines_out_of_the_ring_are_counted_over_the_range(ctest_t *test) {
    mix_sales_book *book = attend_night(entry_word);
    attend_answer answer;
    book->lines_written += MIX_SALES_LINES;
    CHECK(test, attend_reset(book));
    answer = attend_ask(MIX_TOOL_NIGHTS, CALL_CALLER_PERSON, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-11\"}");
    CHECK(test, strstr(answer.text, "Total: 0 visitors (0 paid, 0 comps); income 0.00 EUR, bar 0.00 EUR, 9 receipts; no visitors\n"
                                    "Lines no longer kept for 9 receipts; the sums leave them out.\n") != NULL);
}

static void t_a_listed_product_outside_the_category_counts_too(ctest_t *test) {
    mix_entries_set entries = {.pos_ids = {RUM}, .count = 1};
    attend_answer answer;
    CHECK(test, attend_reset(attend_night(entry_word)));
    CHECK(test, attend_fold_entries(&entries, 5000));
    answer = attend_ask(MIX_TOOL_NIGHTS, CALL_CALLER_PERSON, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-10\"}");
    CHECK(test, strstr(answer.text, "\nEntry products: the category \xd0\x92\xd1\x85\xd0\xbe\xd0\xb4 plus 1 set with "
                                    "set_sales_entries: 4 products.\n") != NULL);
    CHECK(test, strstr(answer.text, "\n2026-01-09: 8 visitors (5 paid, 3 comps);") != NULL);
    CHECK(test, strstr(answer.text, "\n2026-01-10: 3 visitors (3 paid, 0 comps);") != NULL);
    CHECK(test, strstr(answer.text, "\nTotal: 11 visitors (8 paid, 3 comps);") != NULL);
}

static void t_the_old_range_names_are_still_read(ctest_t *test) {
    attend_answer answer = nights("{\"from\":\"2026-01-10\",\"to\":\"2026-01-10\"}");
    CHECK(test, !answer.is_error);
    CHECK(test, strstr(answer.text, "Attendance per night, night of 2026-01-10\n") == answer.text);
    answer = nights("{\"from_date\":\"2026-01-10\",\"from\":\"2026-01-10\",\"to_date\":\"2026-01-10\"}");
    CHECK_EQ_STR(test, answer.text, "Failed: give from_date or from, not both");
    answer = nights("{\"from_date\":\"2026-01-10\",\"to_date\":\"2026-01-10\",\"to\":\"2026-01-10\"}");
    CHECK_EQ_STR(test, answer.text, "Failed: give to_date or to, not both");
}

CTEST_SUITE("mix_attend_range",
            {"each_night_with_sales_has_a_line_and_the_range_a_total", t_each_night_with_sales_has_a_line_and_the_range_a_total},
            {"one_night_is_a_range_of_one", t_one_night_is_a_range_of_one},
            {"a_range_without_sales_says_so", t_a_range_without_sales_says_so},
            {"62_nights_pass_and_63_are_refused", t_62_nights_pass_and_63_are_refused},
            {"lines_out_of_the_ring_are_counted_over_the_range", t_lines_out_of_the_ring_are_counted_over_the_range},
            {"a_listed_product_outside_the_category_counts_too", t_a_listed_product_outside_the_category_counts_too},
            {"the_old_range_names_are_still_read", t_the_old_range_names_are_still_read})
