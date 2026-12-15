#include "ctest/ctest.h"
#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"

enum { NIGHT = 20462, SOLD = 41 };

static const mix_kit_line sale[] = {{"7001", 2000, 900, 0}, {"7002", 1000, 350, 0}, {"9001", 1000, 100, MIX_LINE_TIP}};
static const mix_kit_line back[] = {{"7001", -2000, -900, 0}};
static const mix_kit_line with_void[] = {{"7001", 2000, 900, 0}, {"7002", 1000, 350, MIX_KEPT_VOID}};

static mix_sales_row *sold(mix_sales_book *book, uint8_t count, const mix_kit_line *lines) {
    kit_lines(&(mix_kit_receipt){.receipt = SOLD, .night = NIGHT, .reg = MIX_REG_BAR, .count = count, .lines = lines});
    return &book->rows[0];
}

static mix_sales_amounts amounts_at(mix_sales_book *book, mix_sales_row *row, int32_t total_cents) {
    mix_sales_amounts amounts;
    row->total_cents = total_cents;
    row->flags |= MIX_ROW_TOTAL;
    if (!mix_sales_amounts_of(book, row, &amounts)) amounts.lines_cents = -1;
    return amounts;
}

static void t_an_equal_total_has_no_discount(ctest_t *test) {
    mix_sales_book *book = kit_reset();
    mix_sales_amounts amounts = amounts_at(book, sold(book, 3, sale), 1350);
    CHECK_EQ_I64(test, amounts.lines_cents, 1350);
    CHECK_EQ_I64(test, amounts.tip_cents, 100);
    CHECK_EQ_I64(test, amounts.total_cents, 1350);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
    CHECK_EQ_I64(test, amounts.above_cents, 0);
}

static void t_a_lower_total_is_a_discount_and_a_higher_one_is_not(ctest_t *test) {
    mix_sales_book *book = kit_reset();
    mix_sales_amounts amounts = amounts_at(book, sold(book, 3, sale), 725);
    CHECK_EQ_I64(test, amounts.total_cents, 725);
    CHECK_EQ_I64(test, amounts.discount_cents, 625);
    CHECK_EQ_I64(test, amounts.above_cents, 0);
    amounts = amounts_at(book, &book->rows[0], 1400);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
    CHECK_EQ_I64(test, amounts.above_cents, 50);
}

static void t_a_refund_takes_back_its_discount(ctest_t *test) {
    mix_sales_book *book = kit_reset();
    mix_sales_row *row = sold(book, 1, back);
    mix_sales_amounts amounts;
    row->kind = MIX_KIND_REFUND;
    amounts = amounts_at(book, row, -900);
    CHECK_EQ_I64(test, amounts.total_cents, -900);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
    amounts = amounts_at(book, row, -450);
    CHECK_EQ_I64(test, amounts.discount_cents, -450);
    CHECK_EQ_I64(test, amounts.above_cents, 0);
}

static void t_a_deleted_line_counts_nowhere(ctest_t *test) {
    mix_sales_book *book = kit_reset();
    mix_sales_amounts amounts = amounts_at(book, sold(book, 2, with_void), 900);
    CHECK_EQ_I64(test, amounts.lines_cents, 900);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.cents, 900);
    CHECK(test, !mix_sales_line_counts(mix_sales_line_at(book, 1)));
    CHECK(test, mix_sales_line_counts(mix_sales_line_at(book, 0)));
    CHECK(test, !mix_sales_line_counts(NULL));
}

static void t_without_a_total_the_lines_stand(ctest_t *test) {
    mix_sales_book *book = kit_reset();
    mix_sales_amounts amounts;
    CHECK(test, mix_sales_amounts_of(book, sold(book, 3, sale), &amounts));
    CHECK_EQ_I64(test, amounts.total_cents, 1350);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
}

static void t_lines_out_of_the_ring_give_no_amounts(ctest_t *test) {
    mix_sales_book *book = kit_reset();
    mix_sales_row *row = sold(book, 3, sale);
    mix_sales_amounts amounts;
    book->lines_written += MIX_SALES_LINES;
    CHECK(test, !mix_sales_amounts_of(book, row, &amounts));
    CHECK(test, !mix_sales_amounts_of(book, NULL, &amounts));
}

CTEST_SUITE("mix_sales_amounts",
            {"an_equal_total_has_no_discount", t_an_equal_total_has_no_discount},
            {"a_lower_total_is_a_discount_and_a_higher_one_is_not", t_a_lower_total_is_a_discount_and_a_higher_one_is_not},
            {"a_refund_takes_back_its_discount", t_a_refund_takes_back_its_discount},
            {"a_deleted_line_counts_nowhere", t_a_deleted_line_counts_nowhere},
            {"without_a_total_the_lines_stand", t_without_a_total_the_lines_stand},
            {"lines_out_of_the_ring_give_no_amounts", t_lines_out_of_the_ring_give_no_amounts})
