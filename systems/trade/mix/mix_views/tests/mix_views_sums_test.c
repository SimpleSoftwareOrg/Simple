#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_views/tests/mix_views_fixture.h"

static void t_products_are_ranked_by_revenue_with_their_share(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, answer.replied);
    CHECK(test, !answer.is_error);
    CHECK_EQ_STR(test, answer.text,
                 "Sales per product, night of 2026-01-09: total 27.50 EUR, bar income 17.50 EUR\n"
                 "Entry: 2 for 10.00 EUR, 36.36%\n"
                 "Lager: 2 for 9.00 EUR, 32.72%\n"
                 "Rum: 1 for 6.00 EUR, 21.81%\n"
                 "inventory 7777: 1 for 2.50 EUR, 9.09%\n");
}

static void t_a_category_narrows_the_products(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_PRODUCTS, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-10\",\"category\":\"Beer\"}");
    CHECK_EQ_STR(test, answer.text,
                 "Sales per product, nights 2026-01-09 to 2026-01-10: total 22.50 EUR, bar income 31.00 EUR; category Beer\n"
                 "Lager: 5 for 22.50 EUR, 100.00%\n");
}

static void t_bar_payments_that_differ_from_the_lines_are_said(ctest_t *test) {
    mix_sales_book *book = stock_night();
    views_answer answer;
    kit_money(41, NIGHT, 1550, 100);
    answer = views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, "Mismatch at the bar: receipts 16.00 EUR, payments 15.50 EUR.\n") != NULL);
}

static void discount(mix_sales_book *book, uint32_t receipt, int32_t total_cents) {
    for (uint32_t place = 0; place < book->row_count; place++) {
        if (book->rows[place].receipt == receipt) book->rows[place].total_cents = total_cents;
    }
}

static void t_a_receipt_discount_is_taken_off_the_income_and_said(ctest_t *test) {
    static const char gap[] = "Discounts: 8.00 EUR on 1 bar receipt (53%: 1), not taken off the sales above.\n"
                              "Income by receipt totals: 19.50 EUR.\n";
    mix_sales_book *book = stock_night();
    views_answer answer;
    discount(book, 41, 800);
    kit_money(41, NIGHT, 800, 100);
    answer = views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, ": total 27.50 EUR, bar income 9.50 EUR\n") != NULL);
    CHECK(test, strstr(answer.text, "Lager: 2 for 9.00 EUR, 32.72%\n") != NULL);
    CHECK(test, strstr(answer.text, gap) != NULL);
    CHECK(test, strstr(answer.text, "Mismatch") == NULL);
    answer = views_ask(book, MIX_TOOL_CATEGORIES, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, gap) != NULL);
    answer = views_ask(book, MIX_TOOL_HOURS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, gap) != NULL);
}

static void t_a_night_with_payments_only_is_not_called_empty(ctest_t *test) {
    const mix_sales_book *book = stock_menu();
    static const char one[] = "1 receipt has a payment but no lines read; not in these sums.\n";
    views_answer answer;
    kit_money_at(90, 500, 0);
    answer = views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, one) != NULL);
    CHECK(test, strstr(answer.text, "No sales.") == NULL);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_CATEGORIES, "{\"date\":\"2026-01-09\"}").text, one) != NULL);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_HOURS, "{\"date\":\"2026-01-09\"}").text, one) != NULL);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-10\"}").text, "No sales.") != NULL);
}

static void t_discounts_are_counted_by_till_and_rate(ctest_t *test) {
    mix_sales_book *book = stock_night();
    discount(book, 41, 850);
    discount(book, 42, 900);
    discount(book, 46, 125);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}").text,
                       "Discounts: 9.75 EUR on 1 door receipt, 2 bar receipts (10%: 1, 50%: 2), not taken off the sales above.\n"
                       "Income by receipt totals: 17.75 EUR.\n") != NULL);
}

static void t_a_discounted_receipt_that_is_deleted_counts_nowhere(ctest_t *test) {
    mix_sales_book *book = stock_night();
    discount(book, 44, 100);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}").text, "Discounts") == NULL);
}

static void t_a_total_above_its_lines_is_said(ctest_t *test) {
    mix_sales_book *book = stock_night();
    discount(book, 46, 300);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}").text,
                       "Receipt totals above their lines: 0.50 EUR, not in the sales above.\n"
                       "Income by receipt totals: 28.00 EUR.\n") != NULL);
}

static void t_categories_show_shares_comps_and_tips(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_CATEGORIES, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-10\"}");
    CHECK_EQ_STR(test, answer.text,
                 "Sales per category, nights 2026-01-09 to 2026-01-10: total 41.00 EUR\n"
                 "Beer 5 for 22.50 EUR, 54.87%\n"
                 "Spirits 1 for 6.00 EUR, 14.63%\n"
                 "no category 3 for 12.50 EUR, 30.48%\n"
                 "Comps at the door: 1\n"
                 "Tips: 1.00 EUR\n");
}

static void t_hours_run_from_noon_to_noon(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_HOURS, "{\"date\":\"2026-01-09\"}");
    CHECK_EQ_STR(test, answer.text,
                 "Sales per hour, night of 2026-01-09: total 27.50 EUR\n"
                 "22:00 total 10.00 EUR: no category 2 for 10.00 EUR\n"
                 "23:00 total 15.00 EUR: Beer 2 for 9.00 EUR; Spirits 1 for 6.00 EUR\n"
                 "01:00 total 2.50 EUR: no category 1 for 2.50 EUR\n");
}

static void t_an_empty_night_says_so(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_HOURS, "{\"date\":\"2026-02-01\"}");
    CHECK_EQ_STR(test, answer.text, "Sales per hour, night of 2026-02-01: total 0.00 EUR\nNo sales.\n");
    answer = views_ask(stock_night(), MIX_TOOL_PRODUCTS, "{\"date\":\"2026-02-01\"}");
    CHECK_EQ_STR(test, answer.text, "Sales per product, night of 2026-02-01: total 0.00 EUR, bar income 0.00 EUR\nNo sales.\n");
}

static void t_lines_out_of_the_ring_are_counted(ctest_t *test) {
    mix_sales_book *book = stock_night();
    views_answer answer;
    book->lines_written += MIX_SALES_LINES;
    answer = views_ask(book, MIX_TOOL_CATEGORIES, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, "No sales.\nLines no longer kept for 4 receipts; the sums leave them out.\n") != NULL);
}

static void t_a_full_length_name_is_shown_in_whole_letters(ctest_t *test) {
    mix_sales_book *book = stock_night();
    views_answer answer;
    kit_item_name(RUM, "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
    answer = views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, "\nЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ: 1 for 6.00 EUR") != NULL);
}

static void t_a_part_quantity_shows_two_places(ctest_t *test) {
    static const mix_kit_line half[] = {{"1002", 500, 300, 0}};
    mix_sales_book *book = stock_menu();
    views_answer answer;
    views_sell(&(views_receipt){.receipt = 7, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_BAR,
                                .status = MIX_STATUS_NORMAL, .count = 1, .lines = half});
    answer = views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, "Rum: 0.50 for 3.00 EUR, 100.00%\n") != NULL);
}

static void t_receipts_with_more_lines_than_were_read_are_counted(ctest_t *test) {
    static const char one[] = "1 receipt has more lines than were read; the sums miss those lines.\n";
    static const uint16_t tools[] = {MIX_TOOL_PRODUCTS, MIX_TOOL_CATEGORIES, MIX_TOOL_HOURS};
    mix_sales_book *book = stock_night();
    for (uint32_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK(test, strstr(views_ask(book, tools[index], "{\"date\":\"2026-01-09\"}").text, "than were read") == NULL);
    }
    book->rows[0].flags |= MIX_ROW_MORE;
    for (uint32_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK(test, strstr(views_ask(book, tools[index], "{\"date\":\"2026-01-09\"}").text, one) != NULL);
    }
}

CTEST_SUITE("mix_views_sums",
            {"products_are_ranked_by_revenue_with_their_share", t_products_are_ranked_by_revenue_with_their_share},
            {"a_category_narrows_the_products", t_a_category_narrows_the_products},
            {"bar_payments_that_differ_from_the_lines_are_said", t_bar_payments_that_differ_from_the_lines_are_said},
            {"a_receipt_discount_is_taken_off_the_income_and_said", t_a_receipt_discount_is_taken_off_the_income_and_said},
            {"a_night_with_payments_only_is_not_called_empty", t_a_night_with_payments_only_is_not_called_empty},
            {"discounts_are_counted_by_till_and_rate", t_discounts_are_counted_by_till_and_rate},
            {"a_discounted_receipt_that_is_deleted_counts_nowhere", t_a_discounted_receipt_that_is_deleted_counts_nowhere},
            {"a_total_above_its_lines_is_said", t_a_total_above_its_lines_is_said},
            {"categories_show_shares_comps_and_tips", t_categories_show_shares_comps_and_tips},
            {"hours_run_from_noon_to_noon", t_hours_run_from_noon_to_noon},
            {"an_empty_night_says_so", t_an_empty_night_says_so},
            {"lines_out_of_the_ring_are_counted", t_lines_out_of_the_ring_are_counted},
            {"a_full_length_name_is_shown_in_whole_letters", t_a_full_length_name_is_shown_in_whole_letters},
            {"receipts_with_more_lines_than_were_read_are_counted", t_receipts_with_more_lines_than_were_read_are_counted},
            {"a_part_quantity_shows_two_places", t_a_part_quantity_shows_two_places})
