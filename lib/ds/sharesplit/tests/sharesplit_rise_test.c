#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/sharesplit/sharesplit.h"
#include "lib/ds/sharesplit/tests/sharesplit_kit.h"

enum { POINT = SHARESPLIT_KIT_POINT, PRICE = 100 };

static sharesplit_answer move(uint32_t before_ppm, uint32_t after_ppm) {
    sharesplit_kit_case given = {before_ppm, after_ppm, 1, {sharesplit_kit_run(1, PRICE)}};
    return sharesplit_kit_first(&given)->answer;
}

static void check_rise(ctest_t *test, sharesplit_answer answer, uint64_t rise_ppm, bool moved) {
    CHECK_EQ_U64(test, answer.rise_ppm, rise_ppm);
    CHECK_EQ_U64(test, answer.explained_ppm, rise_ppm);
    CHECK_EQ_U64(test, answer.moved, moved);
}

static void t_a_reset_between_the_samples(ctest_t *test) {
    check_rise(test, move(90 * POINT, 4 * POINT), 4 * POINT, true);
    check_rise(test, move(90 * POINT, 0), 0, true);
    check_rise(test, move(5 * POINT, 4 * POINT), 4 * POINT, true);
    check_rise(test, move(POINT, 0), 0, true);
}

static void t_a_fall_of_less_than_a_point_is_no_reset(ctest_t *test) {
    check_rise(test, move(5 * POINT, 4 * POINT + 1), 0, false);
}

static void t_a_meter_that_stands_still_has_no_rise(ctest_t *test) {
    check_rise(test, move(5 * POINT, 5 * POINT), 0, false);
    check_rise(test, move(5 * POINT, 5 * POINT + 1), 1, true);
}

static void t_a_rise_after_a_reset_is_not_entered(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(0, 0, 0);
    sharesplit_kit_case given = {9 * POINT, 4 * POINT, 1, {sharesplit_kit_run(1, PRICE)}};
    (void)sharesplit_kit_add(&given);
    CHECK_EQ_U64(test, book->entered, 0);
    (void)sharesplit_kit_one(PRICE, 4 * POINT);
    CHECK_EQ_U64(test, book->entered, 1);
}

static void t_a_rise_beside_an_unknown_price_is_not_entered(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(0, 0, 0);
    sharesplit_kit_case given = {0, POINT, 2, {sharesplit_kit_run(1, PRICE), sharesplit_kit_unpriced(2)}};
    (void)sharesplit_kit_add(&given);
    CHECK_EQ_U64(test, book->entered, 0);
}

static void refused(ctest_t *test, uint32_t before_ppm, uint32_t after_ppm, uint64_t second_price) {
    const sharesplit_book *book = sharesplit_kit_book(5, PRICE, POINT);
    sharesplit_kit_case given = {before_ppm, after_ppm, 2, {sharesplit_kit_run(1, 1), sharesplit_kit_run(2, second_price)}};
    const sharesplit_kit_result *result = sharesplit_kit_add(&given);
    CHECK(test, !result->taken);
    CHECK_EQ_U64(test, result->parts[0].run, UINT64_MAX);
    CHECK_EQ_U64(test, result->answer.rise_ppm, 0);
    CHECK_EQ_U64(test, book->entered, 5);
}

static void t_what_is_too_large_is_refused(ctest_t *test) {
    refused(test, 0, SHARESPLIT_USED_MOST_PPM + 1, 1);
    refused(test, SHARESPLIT_USED_MOST_PPM + 1, POINT, 1);
    refused(test, 0, POINT, SHARESPLIT_PRICE_MOST);
    refused(test, 0, POINT, UINT64_MAX);
}

static void t_the_largest_numbers_are_exact(ctest_t *test) {
    const sharesplit_book *book = sharesplit_kit_book(5, SHARESPLIT_PRICE_MOST, SHARESPLIT_USED_MOST_PPM);
    const sharesplit_kit_result *result = sharesplit_kit_one(SHARESPLIT_PRICE_MOST, SHARESPLIT_USED_MOST_PPM);
    CHECK(test, result->taken);
    CHECK_EQ_U64(test, book->entered, 6);
    CHECK_EQ_U64(test, result->parts[0].share_ppm, SHARESPLIT_USED_MOST_PPM);
    CHECK_EQ_U64(test, sharesplit_expect(book, SHARESPLIT_PRICE_MOST).share_ppm, SHARESPLIT_USED_MOST_PPM);
}

CTEST_SUITE("sharesplit_rise", {"a_reset_between_the_samples", t_a_reset_between_the_samples},
            {"a_fall_of_less_than_a_point_is_no_reset", t_a_fall_of_less_than_a_point_is_no_reset},
            {"a_meter_that_stands_still_has_no_rise", t_a_meter_that_stands_still_has_no_rise},
            {"a_rise_after_a_reset_is_not_entered", t_a_rise_after_a_reset_is_not_entered},
            {"a_rise_beside_an_unknown_price_is_not_entered", t_a_rise_beside_an_unknown_price_is_not_entered},
            {"what_is_too_large_is_refused", t_what_is_too_large_is_refused},
            {"the_largest_numbers_are_exact", t_the_largest_numbers_are_exact})
