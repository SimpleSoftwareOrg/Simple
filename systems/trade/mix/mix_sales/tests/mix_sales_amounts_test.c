#include "ctest/ctest.h"
#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"

enum { NIGHT = 20462, SOLD = 41 };

static const mix_kit_line sale[] = {{"7001", 2000, 900, 0}, {"7002", 1000, 350, 0}, {"9001", 1000, 100, MIX_LINE_TIP}};
static const mix_kit_line back[] = {{"7001", -2000, -900, 0}};
static const mix_kit_line with_void[] = {{"7001", 2000, 900, 0}, {"7002", 1000, 350, MIX_KEPT_VOID}};

static mix_sales_row *sold(mix_sales_book *book, uint8_t count, const mix_kit_line *lines) {
    mix_sales_kit_lines(&(mix_kit_receipt){.receipt = SOLD, .night = NIGHT, .reg = MIX_REG_BAR, .count = count, .lines = lines});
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
    mix_sales_book *book = mix_sales_kit_reset();
    mix_sales_amounts amounts = amounts_at(book, sold(book, 3, sale), 1350);
    CHECK_EQ_I64(test, amounts.lines_cents, 1350);
    CHECK_EQ_I64(test, amounts.tip_cents, 100);
    CHECK_EQ_I64(test, amounts.total_cents, 1350);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
    CHECK_EQ_I64(test, amounts.above_cents, 0);
}

static void t_a_lower_total_is_a_discount_and_a_higher_one_is_not(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    mix_sales_amounts amounts = amounts_at(book, sold(book, 3, sale), 725);
    CHECK_EQ_I64(test, amounts.total_cents, 725);
    CHECK_EQ_I64(test, amounts.discount_cents, 625);
    CHECK_EQ_I64(test, amounts.above_cents, 0);
    amounts = amounts_at(book, &book->rows[0], 1400);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
    CHECK_EQ_I64(test, amounts.above_cents, 50);
}

static void t_a_refund_takes_back_its_discount(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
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

static void check_taken(ctest_t *test, const mix_sales_book *book, uint32_t receipt) {
    mix_sales_amounts amounts;
    CHECK(test, mix_sales_amounts_of(book, mix_sales_row_of(book, receipt), &amounts));
    CHECK_EQ_I64(test, amounts.lines_cents, -1000);
    CHECK_EQ_I64(test, amounts.tip_cents, -100);
    CHECK_EQ_I64(test, amounts.total_cents, -800);
    CHECK_EQ_I64(test, amounts.discount_cents, -200);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.cents, -900);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.quantity_milli, -2000);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->tip_cents, -100);
}

static const mix_kit_line given_as_plus[] = {{"A", 2000, 900, 0}, {"T", 1000, 100, MIX_LINE_TIP}};
static const mix_kit_line given_as_minus[] = {{"A", -2000, -900, 0}, {"T", -1000, -100, MIX_LINE_TIP}};

static void t_a_refund_takes_away_however_it_was_written(ctest_t *test) {
    const mix_kit_line *lines[2] = {given_as_plus, given_as_minus};
    for (uint32_t way = 0; way < 4u; way++) {
        const mix_kit_receipt receipt = {7, NIGHT, 2, 2, lines[way % 2u]};
        mix_sales_book *book = mix_sales_kit_reset();
        kit_refund(&receipt, way < 2u ? 800 : -800);
        check_taken(test, book, 7);
    }
}

static const mix_kit_line free_back[] = {{"A", 3000, 0, 0}};
static const mix_kit_line price_below[] = {{"A", 2000, -900, 0}};

static void t_free_entries_given_back_leave(ctest_t *test) {
    const mix_kit_receipt receipt = {7, NIGHT, 2, 1, free_back};
    mix_sales_book *book = mix_sales_kit_reset();
    kit_refund(&receipt, 0);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.quantity_milli, -3000);
}

static void t_a_price_below_nothing_turns_the_pieces(ctest_t *test) {
    const mix_kit_receipt receipt = {7, NIGHT, 2, 1, price_below};
    mix_sales_book *book = mix_sales_kit_reset();
    kit_refund_at(&receipt, -900, -450);
    CHECK_EQ_I64(test, mix_sales_line_at(book, 0)->quantity_milli, -2000);
    CHECK_EQ_I64(test, mix_sales_line_at(book, 0)->unit_cents, 450);
    CHECK_EQ_I64(test, mix_sales_line_at(book, 0)->line_cents, -900);
}

static const mix_kit_line free_and_price_below[] = {{"A", 1000, -1500, 0}, {"B", 1000, 0, 0}};
static const mix_kit_line free_and_paid[] = {{"A", 1000, 1500, 0}, {"B", 1000, 0, 0}};

static void t_a_free_entry_leaves_with_the_paid_one(ctest_t *test) {
    const mix_kit_receipt below = {7, NIGHT, 2, 2, free_and_price_below};
    const mix_kit_receipt ordinary = {7, NIGHT, 2, 2, free_and_paid};
    mix_sales_book *book = mix_sales_kit_reset();
    kit_refund_at(&below, -1500, -1500);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.cents, -1500);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.quantity_milli, -2000);
    book = mix_sales_kit_reset();
    kit_refund(&ordinary, 1500);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.cents, -1500);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.quantity_milli, -2000);
}

static void t_the_lowest_number_turns_into_the_highest(ctest_t *test) {
    static const mix_kit_line lowest[] = {{"A", INT32_MIN, 900, 0}};
    const mix_kit_receipt receipt = {7, NIGHT, 2, 1, lowest};
    mix_sales_book *book = mix_sales_kit_reset();
    kit_refund(&receipt, 900);
    CHECK_EQ_I64(test, mix_sales_line_at(book, 0)->quantity_milli, INT32_MAX);
    CHECK_EQ_I64(test, mix_sales_line_at(book, 0)->line_cents, -900);
}

static void t_a_sale_stays_as_sent(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    mix_sales_kit_lines(&(mix_kit_receipt){7, NIGHT, 2, 1, price_below});
    CHECK_EQ_I64(test, mix_sales_line_at(book, 0)->quantity_milli, 2000);
    CHECK_EQ_I64(test, mix_sales_line_at(book, 0)->line_cents, -900);
}

static void t_a_refund_that_replaces_itself_counts_once(ctest_t *test) {
    static const mix_kit_line first[] = {{"A", 5000, 2000, 0}, {"A", 1000, 400, MIX_KEPT_VOID}};
    const mix_kit_receipt early = {7, NIGHT, 2, 2, first};
    const mix_kit_receipt later = {7, NIGHT, 2, 2, given_as_plus};
    const mix_kit_receipt again = {7, NIGHT, 2, 2, given_as_minus};
    mix_sales_book *book = mix_sales_kit_reset();
    kit_refund(&early, 2000);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.cents, -2000);
    kit_refund(&later, 800);
    check_taken(test, book, 7);
    kit_refund(&again, -800);
    check_taken(test, book, 7);
}

static void t_a_deleted_line_counts_nowhere(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    mix_sales_amounts amounts = amounts_at(book, sold(book, 2, with_void), 900);
    CHECK_EQ_I64(test, amounts.lines_cents, 900);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
    CHECK_EQ_I64(test, mix_sales_night_of(book, NIGHT)->uncategorised.cents, 900);
    CHECK(test, !mix_sales_line_counts(mix_sales_line_at(book, 1)));
    CHECK(test, mix_sales_line_counts(mix_sales_line_at(book, 0)));
    CHECK(test, !mix_sales_line_counts(NULL));
}

static void t_without_a_total_the_lines_stand(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
    mix_sales_amounts amounts;
    CHECK(test, mix_sales_amounts_of(book, sold(book, 3, sale), &amounts));
    CHECK_EQ_I64(test, amounts.total_cents, 1350);
    CHECK_EQ_I64(test, amounts.discount_cents, 0);
}

static void t_lines_out_of_the_ring_give_no_amounts(ctest_t *test) {
    mix_sales_book *book = mix_sales_kit_reset();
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
            {"a_refund_takes_away_as_written", t_a_refund_takes_away_however_it_was_written},
            {"free_entries_given_back_leave", t_free_entries_given_back_leave},
            {"a_price_below_nothing_turns_pieces", t_a_price_below_nothing_turns_the_pieces},
            {"a_free_entry_leaves_with_a_paid_one", t_a_free_entry_leaves_with_the_paid_one},
            {"the_lowest_number_turns_to_highest", t_the_lowest_number_turns_into_the_highest},
            {"a_sale_stays_as_sent", t_a_sale_stays_as_sent},
            {"a_refund_sent_again_counts_once", t_a_refund_that_replaces_itself_counts_once},
            {"a_deleted_line_counts_nowhere", t_a_deleted_line_counts_nowhere},
            {"without_a_total_the_lines_stand", t_without_a_total_the_lines_stand},
            {"lines_out_of_the_ring_give_no_amounts", t_lines_out_of_the_ring_give_no_amounts})
