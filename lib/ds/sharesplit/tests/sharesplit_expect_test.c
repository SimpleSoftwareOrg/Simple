#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/sharesplit/sharesplit.h"
#include "lib/ds/sharesplit/tests/sharesplit_kit.h"

enum { PRICE = 1000 };

static void check_expected(ctest_t *test, const sharesplit_book *book, uint64_t list_price,
                           uint64_t share_ppm) {
    sharesplit_expected expected = sharesplit_expect(book, list_price);
    CHECK(test, expected.known);
    CHECK_EQ_U64(test, expected.share_ppm, share_ppm);
}

static void check_rest(ctest_t *test, uint32_t rise_ppm, uint32_t not_explained_ppm) {
    const sharesplit_kit_result *result = sharesplit_kit_one(PRICE, rise_ppm);
    CHECK_EQ_U64(test, result->answer.not_explained_ppm, not_explained_ppm);
    CHECK_EQ_U64(test, result->parts[0].share_ppm, rise_ppm - not_explained_ppm);
}

static void t_too_few_rises_give_no_expectation(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(4, PRICE, 50);
    CHECK(test, !sharesplit_expect(book, PRICE).known);
    CHECK_EQ_U64(test, sharesplit_expect(book, PRICE).share_ppm, 0);
    check_rest(test, 900, 0);
    check_expected(test, book, PRICE, 50);
}

static void t_it_is_the_middle_of_the_rises(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(0, 0, 0);
    (void)sharesplit_kit_one(10 * PRICE, 60);
    (void)sharesplit_kit_one(PRICE, 20);
    (void)sharesplit_kit_one(PRICE, 30);
    (void)sharesplit_kit_one(2 * PRICE, 100);
    (void)sharesplit_kit_one(PRICE, 40);
    check_expected(test, book, PRICE, 30);
    check_expected(test, book, 3 * PRICE, 90);
    check_expected(test, book, PRICE / 2 + 1, 15);
    check_expected(test, book, 0, 0);
}

static void t_of_two_middle_rises_it_is_the_lower(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(3, PRICE, 60);
    (void)sharesplit_kit_one(PRICE, 40);
    (void)sharesplit_kit_one(PRICE, 40);
    (void)sharesplit_kit_one(PRICE, 40);
    check_expected(test, book, PRICE, 40);
}

static void t_only_the_last_twenty_count(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(20, PRICE, 50);
    for (uint32_t index = 0; index < 10; index++) (void)sharesplit_kit_one(PRICE, 30);
    check_expected(test, book, PRICE, 30);
    for (uint32_t index = 0; index < 10; index++) (void)sharesplit_kit_one(PRICE, 40);
    check_expected(test, book, PRICE, 30);
    (void)sharesplit_kit_one(PRICE, 40);
    check_expected(test, book, PRICE, 40);
}

static void t_more_than_twice_the_usual_is_not_explained(ctest_t *test) {
    CHECK(test, sharesplit_kit_book(5, 2 * PRICE, 101) != NULL);
    check_rest(test, 100, 0);
    check_rest(test, 101, 0);
    check_rest(test, 102, 1);
    CHECK(test, sharesplit_kit_book(5, 2 * PRICE, 101) != NULL);
    check_rest(test, 1000, 899);
}

static void t_only_the_explained_part_is_entered(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(5, PRICE, 50);
    for (uint32_t index = 0; index < 5; index++) {
        check_expected(test, book, PRICE, 50);
        (void)sharesplit_kit_one(PRICE, 900);
    }
    (void)sharesplit_kit_one(PRICE, 900);
    check_expected(test, book, PRICE, 100);
}

static void t_a_rise_that_nobody_explains_is_not_entered(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(5, 1000 * PRICE, 1);
    CHECK_EQ_U64(test, sharesplit_kit_one(1, 900)->answer.not_explained_ppm, 900);
    CHECK_EQ_U64(test, book->entered, 5);
}

static void t_a_price_above_the_largest_has_no_expectation(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(5, PRICE, 50);
    CHECK(test, sharesplit_expect(book, SHARESPLIT_PRICE_MOST).known);
    CHECK(test, !sharesplit_expect(book, SHARESPLIT_PRICE_MOST + 1).known);
}

CTEST_SUITE("sharesplit_expect", {"too_few_rises_give_no_expectation", t_too_few_rises_give_no_expectation},
            {"it_is_the_middle_of_the_rises", t_it_is_the_middle_of_the_rises},
            {"of_two_middle_rises_it_is_the_lower", t_of_two_middle_rises_it_is_the_lower},
            {"only_the_last_twenty_count", t_only_the_last_twenty_count},
            {"more_than_twice_the_usual_is_not_explained", t_more_than_twice_the_usual_is_not_explained},
            {"only_the_explained_part_is_entered", t_only_the_explained_part_is_entered},
            {"a_rise_that_nobody_explains_is_not_entered", t_a_rise_that_nobody_explains_is_not_entered},
            {"a_price_above_the_largest_has_no_expectation", t_a_price_above_the_largest_has_no_expectation})
