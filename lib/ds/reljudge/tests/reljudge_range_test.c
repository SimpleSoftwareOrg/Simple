#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/tests/reljudge_kit.h"

enum { PRICE = 10000, FEE = 200, FEE_AT = 8 };

typedef struct limits {
    int64_t low;
    int64_t high;
} limits;

static reljudge_difference fee_difference(int64_t before, int64_t after) {
    return (reljudge_difference){.before = (uint64_t)before,
                                 .after = (uint64_t)after,
                                 .reason = RELJUDGE_VALUE,
                                 .field = KIT_FEE_FEE,
                                 .offset = FEE_AT,
                                 .kind = KIT_FEE};
}

static reljudge_answer moved_by(const reljudge_row *row, uint16_t country, int64_t price, int64_t difference) {
    reljudge_kit_fee before = reljudge_kit_fee_of(country, price, FEE);
    reljudge_kit_fee after = reljudge_kit_fee_of(country, price, FEE + difference);
    return reljudge_kit_fees(row, &before, &after);
}

static reljudge_verdict verdict_of(const reljudge_row *row, int64_t price, int64_t difference) {
    return moved_by(row, KIT_FRANCE, price, difference).verdict;
}

static void only_from_to(ctest_t *test, const reljudge_row *row, int64_t price, limits range) {
    CHECK_EQ_U64(test, verdict_of(row, price, range.low - 1), RELJUDGE_WRONG);
    CHECK_EQ_U64(test, verdict_of(row, price, range.low), RELJUDGE_WANTED);
    CHECK_EQ_U64(test, verdict_of(row, price, range.high), RELJUDGE_WANTED);
    CHECK_EQ_U64(test, verdict_of(row, price, range.high + 1), RELJUDGE_WRONG);
}

static void t_the_declared_change_is_wanted(ctest_t *test) {
    reljudge_row row = reljudge_kit_french_fee();
    reljudge_answer answer = moved_by(&row, KIT_FRANCE, PRICE, 50);
    reljudge_difference first = fee_difference(FEE, FEE + 50);
    reljudge_kit_is(test, &answer, RELJUDGE_WANTED, &first);
    CHECK_EQ_U64(test, answer.shown, 1);
    CHECK_EQ_U64(test, answer.due, 1);
}

static void t_one_cent_outside_is_wrong(ctest_t *test) {
    reljudge_row row = reljudge_kit_french_fee();
    reljudge_answer answer = moved_by(&row, KIT_BRITAIN, PRICE, 50);
    reljudge_difference first = fee_difference(FEE, FEE + 50);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    first.after = FEE + 1;
    answer = moved_by(&row, KIT_BRITAIN, PRICE, 1);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    answer = moved_by(NULL, KIT_FRANCE, PRICE, 1);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
    first.after = FEE - 1;
    answer = moved_by(NULL, KIT_FRANCE, PRICE, -1);
    reljudge_kit_is(test, &answer, RELJUDGE_WRONG, &first);
}

static void t_one_unit_beyond_a_share_is_allowed_and_two_are_not(ctest_t *test) {
    reljudge_row row = reljudge_kit_french_fee();
    only_from_to(test, &row, PRICE, (limits){39, 56});
    only_from_to(test, &row, 1200, (limits){3, 7});
    only_from_to(test, &row, 1240, (limits){3, 7});
}

static void t_a_share_of_a_negative_number_is_mirrored(ctest_t *test) {
    reljudge_row row = reljudge_kit_french_fee();
    only_from_to(test, &row, -PRICE, (limits){-56, -39});
    only_from_to(test, &row, -1240, (limits){-7, -3});
    row.low = -55;
    row.high = -40;
    only_from_to(test, &row, PRICE, (limits){-56, -39});
    only_from_to(test, &row, -PRICE, (limits){39, 56});
}

static void t_a_range_of_units_is_exact(ctest_t *test) {
    reljudge_row row = reljudge_kit_change(KIT_FEE, KIT_FEE_FEE);
    row.low = -3;
    row.high = 2;
    only_from_to(test, &row, PRICE, (limits){-3, 2});
}

static void t_a_change_that_did_not_show_is_due(ctest_t *test) {
    reljudge_row row = reljudge_kit_french_fee();
    reljudge_answer answer = moved_by(&row, KIT_FRANCE, PRICE, 0);
    reljudge_kit_same(test, &answer);
    CHECK_EQ_U64(test, answer.due, 1);
    answer = moved_by(&row, KIT_BRITAIN, PRICE, 0);
    reljudge_kit_same(test, &answer);
    CHECK_EQ_U64(test, answer.due, 0);
    CHECK_EQ_U64(test, moved_by(&row, KIT_FRANCE, 499, 0).due, 0);
    CHECK_EQ_U64(test, moved_by(&row, KIT_FRANCE, 500, 0).due, 1);
}

static reljudge_answer with_rows(const reljudge_row *rows, const reljudge_kit_order *order, const reljudge_kit_fee *fees) {
    reljudge_record before = reljudge_kit_of_fee(&fees[0]);
    reljudge_record after = reljudge_kit_of_fee(&fees[1]);
    reljudge_book book = reljudge_kit_book(rows, 2);
    reljudge_step step = {.before = {&before, 1}, .after = {&after, 1}};
    if (order != NULL) step.question = reljudge_kit_of_order(order);
    return reljudge_judge(&book, &step);
}

static reljudge_answer both_rows(const reljudge_row *rows, int64_t difference) {
    reljudge_kit_fee fees[] = {reljudge_kit_fee_of(KIT_FRANCE, PRICE, FEE), reljudge_kit_fee_of(KIT_FRANCE, PRICE, FEE + difference)};
    return with_rows(rows, NULL, fees);
}

static void check_two_rows(ctest_t *test, const reljudge_row *rows) {
    reljudge_answer answer = both_rows(rows, 50);
    CHECK_EQ_U64(test, answer.shown, 1);
    CHECK_EQ_U64(test, answer.due, 3);
    CHECK_EQ_U64(test, both_rows(rows, 100).shown, 2);
    CHECK_EQ_U64(test, both_rows(rows, 99).verdict, RELJUDGE_WRONG);
}

static void t_one_of_two_rows_is_enough(ctest_t *test) {
    static reljudge_row rows[2];
    rows[0] = reljudge_kit_french_fee();
    rows[1] = reljudge_kit_change(KIT_FEE, KIT_FEE_FEE);
    rows[1].low = 100;
    rows[1].high = 100;
    check_two_rows(test, rows);
}

static void t_a_row_that_allows_no_change_keeps_the_others_from_being_due(ctest_t *test) {
    static reljudge_row rows[2];
    rows[0] = reljudge_kit_french_fee();
    rows[1] = reljudge_kit_change(KIT_FEE, KIT_FEE_FEE);
    rows[1].low = 100;
    rows[1].high = 100;
    CHECK_EQ_U64(test, both_rows(rows, 0).due, 3);
    rows[1].low = 0;
    CHECK_EQ_U64(test, both_rows(rows, 0).due, 0);
}

static void t_the_row_that_allows_no_change_may_stand_first(ctest_t *test) {
    static reljudge_row rows[2];
    rows[0] = reljudge_kit_change(KIT_FEE, KIT_FEE_FEE);
    rows[0].low = 100;
    rows[0].high = 100;
    rows[1] = reljudge_kit_french_fee();
    CHECK_EQ_U64(test, both_rows(rows, 0).due, 3);
    rows[0].low = 0;
    CHECK_EQ_U64(test, both_rows(rows, 0).due, 0);
}

static void t_the_largest_numbers_do_not_wrap(ctest_t *test) {
    reljudge_row row = reljudge_kit_change(KIT_FEE, KIT_FEE_NUMBER);
    reljudge_kit_fee before = {.number = 0, .price = INT64_MIN};
    reljudge_kit_fee after = {.number = UINT64_MAX, .price = INT64_MIN};
    row.low = -1;
    row.high = INT64_MAX;
    CHECK_EQ_U64(test, reljudge_kit_fees(&row, &before, &after).verdict, RELJUDGE_WRONG);
    CHECK_EQ_U64(test, reljudge_kit_fees(&row, &after, &before).verdict, RELJUDGE_WRONG);
    row.range = RELJUDGE_SHARE;
    row.base.field = KIT_FEE_PRICE;
    CHECK_EQ_U64(test, reljudge_kit_fees(&row, &before, &after).verdict, RELJUDGE_WRONG);
    CHECK_EQ_U64(test, reljudge_kit_fees(&row, &after, &before).verdict, RELJUDGE_WANTED);
}

static reljudge_verdict from_order(const reljudge_row *rows, uint16_t country, int64_t price) {
    reljudge_kit_fee fees[] = {reljudge_kit_fee_of(KIT_BRITAIN, 0, FEE), reljudge_kit_fee_of(KIT_BRITAIN, 0, FEE + 50)};
    reljudge_kit_order order = {.price = price, .country = country};
    return with_rows(rows, &order, fees).verdict;
}

static void t_the_input_can_hold_the_price_and_the_country(ctest_t *test) {
    static reljudge_row rows[2];
    rows[0] = reljudge_kit_french_fee();
    rows[0].base = (reljudge_place){.field = KIT_ORDER_PRICE, .question = KIT_ORDER, .in_question = true};
    rows[0].where[0].place = (reljudge_place){.field = KIT_ORDER_COUNTRY, .question = KIT_ORDER, .in_question = true};
    CHECK_EQ_U64(test, from_order(rows, KIT_FRANCE, PRICE), RELJUDGE_WANTED);
    CHECK_EQ_U64(test, from_order(rows, KIT_FRANCE, 2 * PRICE), RELJUDGE_WRONG);
    CHECK_EQ_U64(test, from_order(rows, KIT_BRITAIN, PRICE), RELJUDGE_WRONG);
}

static void t_a_place_in_another_input_allows_nothing(ctest_t *test) {
    static reljudge_row rows[2];
    rows[0] = reljudge_kit_french_fee();
    rows[0].conditions = 0;
    rows[0].base = (reljudge_place){.field = KIT_ORDER_PRICE, .question = KIT_ORDER, .in_question = true};
    CHECK_EQ_U64(test, from_order(rows, KIT_FRANCE, PRICE), RELJUDGE_WANTED);
    rows[0].base.question = KIT_QUOTE;
    CHECK_EQ_U64(test, from_order(rows, KIT_FRANCE, PRICE), RELJUDGE_WRONG);
    rows[0].base.question = KIT_FEE;
    CHECK_EQ_U64(test, from_order(rows, KIT_FRANCE, PRICE), RELJUDGE_WRONG);
    rows[0].base.question = KIT_UNKNOWN;
    CHECK_EQ_U64(test, from_order(rows, KIT_FRANCE, PRICE), RELJUDGE_WRONG);
    rows[0].base = (reljudge_place){.field = KIT_ORDER_COUNTRY + 2, .question = KIT_ORDER, .in_question = true};
    CHECK_EQ_U64(test, from_order(rows, KIT_FRANCE, PRICE), RELJUDGE_WRONG);
}

static void t_every_condition_must_hold(ctest_t *test) {
    reljudge_row row = reljudge_kit_french_fee();
    row.conditions = 3;
    row.where[1] = (reljudge_condition){.place = {.field = KIT_FEE_NUMBER}, .equals = 7};
    row.where[2] = (reljudge_condition){.place = {.field = KIT_FEE_PRICE}, .equals = PRICE};
    CHECK_EQ_U64(test, verdict_of(&row, PRICE, 50), RELJUDGE_WANTED);
    CHECK_EQ_U64(test, verdict_of(&row, PRICE + 1, 50), RELJUDGE_WRONG);
    row.where[1].equals = 8;
    CHECK_EQ_U64(test, verdict_of(&row, PRICE, 50), RELJUDGE_WRONG);
}

static reljudge_verdict moved_country(uint16_t from, uint16_t into) {
    reljudge_row rows[] = {reljudge_kit_french_fee(), reljudge_kit_change(KIT_FEE, KIT_FEE_COUNTRY)};
    reljudge_kit_fee fees[] = {reljudge_kit_fee_of(from, PRICE, FEE), reljudge_kit_fee_of(into, PRICE, FEE + 50)};
    rows[1].low = -1000;
    rows[1].high = 1000;
    return with_rows(rows, NULL, fees).verdict;
}

static void t_the_old_version_says_the_country(ctest_t *test) {
    CHECK_EQ_U64(test, moved_country(KIT_BRITAIN, KIT_FRANCE), RELJUDGE_WRONG);
    CHECK_EQ_U64(test, moved_country(KIT_FRANCE, KIT_BRITAIN), RELJUDGE_WANTED);
}

CTEST_SUITE("reljudge_range",
            {"the_declared_change_is_wanted", t_the_declared_change_is_wanted},
            {"one_cent_outside_is_wrong", t_one_cent_outside_is_wrong},
            {"one_unit_beyond_a_share_is_allowed_and_two_are_not", t_one_unit_beyond_a_share_is_allowed_and_two_are_not},
            {"a_share_of_a_negative_number_is_mirrored", t_a_share_of_a_negative_number_is_mirrored},
            {"a_range_of_units_is_exact", t_a_range_of_units_is_exact},
            {"a_change_that_did_not_show_is_due", t_a_change_that_did_not_show_is_due},
            {"one_of_two_rows_is_enough", t_one_of_two_rows_is_enough},
            {"a_row_that_allows_no_change_keeps_the_others_from_being_due",
             t_a_row_that_allows_no_change_keeps_the_others_from_being_due},
            {"the_row_that_allows_no_change_may_stand_first", t_the_row_that_allows_no_change_may_stand_first},
            {"the_largest_numbers_do_not_wrap", t_the_largest_numbers_do_not_wrap},
            {"the_input_can_hold_the_price_and_the_country", t_the_input_can_hold_the_price_and_the_country},
            {"a_place_in_another_input_allows_nothing", t_a_place_in_another_input_allows_nothing},
            {"every_condition_must_hold", t_every_condition_must_hold},
            {"the_old_version_says_the_country", t_the_old_version_says_the_country})
