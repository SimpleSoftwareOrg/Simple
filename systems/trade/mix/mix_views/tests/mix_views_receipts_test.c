#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/mix/mix_views/tests/mix_views_fixture.h"

static const char whole_night[] =
    "Receipts of the night of 2026-01-09: 5 receipts\n"
    "22:05 door receipt 42: 10.00 EUR (payment not known yet)\n"
    "  1 x Entry (no category) at 10.00 EUR = 10.00 EUR\n"
    "22:10 door receipt 43: 0.00 EUR (payment not known yet)\n"
    "  1 x Entry (no category) at 0.00 EUR = 0.00 EUR\n"
    "23:10 bar receipt 41: 16.00 EUR (cash 16.00 EUR), tip 1.00 EUR\n"
    "  2 x Lager (Beer) at 4.50 EUR = 9.00 EUR\n"
    "  1 x Rum (Spirits) at 6.00 EUR = 6.00 EUR\n"
    "  1 x inventory 9001 (tip) at 1.00 EUR = 1.00 EUR\n"
    "01:00 bar receipt 46: 2.50 EUR (payment not known yet)\n"
    "  1 x inventory 7777 (no category) at 2.50 EUR = 2.50 EUR\n"
    "01:10 bar receipt 44: 13.50 EUR (payment not known yet), deleted\n"
    "  3 x Lager (Beer) at 4.50 EUR = 13.50 EUR\n";

static void t_a_night_lists_every_receipt_by_time_with_its_lines(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, answer.replied);
    CHECK(test, !answer.is_error);
    CHECK_EQ_STR(test, answer.text, whole_night);
}

static void t_register_and_hour_narrow_the_list(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"register\":\"door\",\"hour\":22}");
    CHECK_EQ_STR(test, answer.text,
                 "Receipts of the night of 2026-01-09, door, hour 22: 2 receipts\n"
                 "22:05 door receipt 42: 10.00 EUR (payment not known yet)\n"
                 "  1 x Entry (no category) at 10.00 EUR = 10.00 EUR\n"
                 "22:10 door receipt 43: 0.00 EUR (payment not known yet)\n"
                 "  1 x Entry (no category) at 0.00 EUR = 0.00 EUR\n");
    answer = views_ask(stock_night(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-10\",\"register\":\"other\"}");
    CHECK_EQ_STR(test, answer.text, "Receipts of the night of 2026-01-10, other: 0 receipts\n");
}

static void t_an_offset_skips_the_first_receipts(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"offset\":4}");
    CHECK_EQ_STR(test, answer.text,
                 "Receipts of the night of 2026-01-09: 5 receipts\n"
                 "01:10 bar receipt 44: 13.50 EUR (payment not known yet), deleted\n"
                 "  3 x Lager (Beer) at 4.50 EUR = 13.50 EUR\n");
}

static void t_a_long_night_comes_in_pages(ctest_t *test) {
    static mix_kit_line many[MIX_LINES_MAX];
    const mix_sales_book *book = stock_menu();
    views_answer answer;
    for (uint32_t index = 0; index < MIX_LINES_MAX; index++) many[index] = (mix_kit_line){"1001", 1000, 450, 0};
    for (uint32_t receipt = 1; receipt <= 20; receipt++) {
        views_sell(&(views_receipt){.receipt = receipt, .night = NIGHT, .minutes_after_noon = 600 + (int32_t)receipt,
                                    .reg = MIX_REG_BAR, .status = MIX_STATUS_NORMAL, .count = MIX_LINES_MAX, .lines = many});
    }
    answer = views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}");
    CHECK(test, answer.replied);
    CHECK(test, strstr(answer.text, "Receipts of the night of 2026-01-09: 20 receipts\n") == answer.text);
    CHECK(test, strstr(answer.text, "More: continue with offset 9.\n") != NULL);
    CHECK(test, strlen(answer.text) < ROWS_TEXT_MAX);
    answer = views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"offset\":18}");
    CHECK(test, strstr(answer.text, "More:") == NULL);
    CHECK(test, strstr(answer.text, "bar receipt 19:") != NULL);
}

static void t_lines_out_of_the_ring_are_said(ctest_t *test) {
    mix_sales_book *book = stock_night();
    views_answer answer;
    book->lines_written += MIX_SALES_LINES;
    answer = views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"register\":\"door\"}");
    CHECK(test, strstr(answer.text, "22:05 door receipt 42: 10.00 EUR (payment not known yet)\n  (lines no longer kept)\n") != NULL);
}

static void t_a_receipt_with_a_payment_and_no_lines_says_so(ctest_t *test) {
    static const char voided[] = ", voided\n  (known from Money only: no lines were read)\n";
    static const char only[] = " bar receipt 90 (cash 5.00 EUR)\n"
                               "  (payment only: its lines were never read; backfill_sales_lines reads a past night)\n";
    mix_sales_book *book = stock_night();
    kit_money_at(90, 500, 0);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text, only) != NULL);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}").text, ": total 27.50 EUR") != NULL);
    book->rows[book->row_count - 1u].money_status = 3;
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text, voided) != NULL);
}

static void t_a_deleted_line_is_listed_as_deleted(ctest_t *test) {
    static const mix_kit_line lines[] = {{"1001", 1000, 450, 0}, {"1002", 1000, 600, MIX_KEPT_VOID}};
    mix_sales_book *book = stock_menu();
    views_sell(&(views_receipt){.receipt = 7, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_BAR,
                                .status = MIX_STATUS_NORMAL, .count = 2, .lines = lines});
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text, "= 6.00 EUR, deleted\n") != NULL);
    CHECK(test, strstr(views_ask(book, MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\"}").text, "Rum") == NULL);
}

static void t_other_tools_are_not_answered_here(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_STATUS, "{}");
    CHECK_EQ_U64(test, answer.outputs, 0);
    answer = views_ask(stock_night(), MIX_TOOL_COUNT, "{}");
    CHECK_EQ_U64(test, answer.outputs, 0);
    answer = views_ask(stock_night(), 5, "{\"from_date\":\"2026-01-09\",\"to_date\":\"2026-01-09\"}");
    CHECK_EQ_U64(test, answer.outputs, 0);
}

static void t_a_receipt_with_more_lines_than_were_read_says_so(ctest_t *test) {
    mix_sales_book *book = stock_night();
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text, "more lines") == NULL);
    book->rows[0].flags |= MIX_ROW_MORE;
    CHECK(test, strstr(views_ask(book, MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\"}").text,
                       "\n  (more lines than these 3: the rest was not read)\n") != NULL);
}

CTEST_SUITE("mix_views_receipts",
            {"a_night_lists_every_receipt_by_time_with_its_lines", t_a_night_lists_every_receipt_by_time_with_its_lines},
            {"register_and_hour_narrow_the_list", t_register_and_hour_narrow_the_list},
            {"an_offset_skips_the_first_receipts", t_an_offset_skips_the_first_receipts},
            {"a_long_night_comes_in_pages", t_a_long_night_comes_in_pages},
            {"lines_out_of_the_ring_are_said", t_lines_out_of_the_ring_are_said},
            {"a_receipt_with_a_payment_and_no_lines_says_so", t_a_receipt_with_a_payment_and_no_lines_says_so},
            {"a_deleted_line_is_listed_as_deleted", t_a_deleted_line_is_listed_as_deleted},
            {"a_receipt_with_more_lines_than_were_read_says_so", t_a_receipt_with_more_lines_than_were_read_says_so},
            {"other_tools_are_not_answered_here", t_other_tools_are_not_answered_here})
