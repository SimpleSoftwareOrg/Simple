#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/scorebook/tests/scorebook_kit.h"

enum { MODEL = 1 };

static void priced(scorebook_key key, uint64_t item, uint64_t price) {
    scorebook_fact fact = scorebook_kit_fact(SCOREBOOK_TRIED, key.model, item, 0);
    fact.key = key;
    fact.price = price;
    (void)scorebook_kit_note(&fact);
}

static void check_price(ctest_t *test, uint32_t model, uint64_t price, scorebook_from from) {
    scorebook_key key = scorebook_kit_key(model);
    scorebook_price seen = scorebook_kit_expect(&key);
    CHECK_EQ_U64(test, seen.price, price);
    CHECK_EQ_U64(test, seen.from, from);
}

static void t_the_ninth_of_ten_prices(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    for (uint64_t item = 1; item <= 10; item++) priced(scorebook_kit_key(MODEL), item, 1100 - 100 * item);
    check_price(test, MODEL, 900, SCOREBOOK_FROM_CELL);
    priced(scorebook_kit_key(MODEL), 11, 1100);
    check_price(test, MODEL, 1000, SCOREBOOK_FROM_CELL);
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    for (uint64_t item = 1; item <= SCOREBOOK_PIECES; item++) priced(scorebook_kit_key(MODEL), item, item);
    check_price(test, MODEL, 58, SCOREBOOK_FROM_CELL);
}

static void t_few_pieces_take_the_highest_of_the_job(ctest_t *test) {
    scorebook_key other_class = {.job = SCOREBOOK_KIT_JOB, .work_class = SCOREBOOK_KIT_CLASS + 1, .model = MODEL + 1};
    scorebook_key other_job = {.job = SCOREBOOK_KIT_JOB + 1, .work_class = SCOREBOOK_KIT_CLASS, .model = MODEL};
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    for (uint64_t item = 1; item <= 9; item++) priced(scorebook_kit_key(MODEL), item, 5);
    priced(other_class, 1, 777);
    priced(other_job, 1, 9999);
    check_price(test, MODEL, 777, SCOREBOOK_FROM_JOB);
    check_price(test, MODEL + 2, 777, SCOREBOOK_FROM_JOB);
    priced(scorebook_kit_key(MODEL), 10, 5);
    check_price(test, MODEL, 5, SCOREBOOK_FROM_CELL);
}

static void t_a_price_of_nothing_is_not_known(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    check_price(test, MODEL, 0, SCOREBOOK_FROM_NOTHING);
    priced(scorebook_kit_key(MODEL), 10, 0);
    check_price(test, MODEL, 0, SCOREBOOK_FROM_NOTHING);
    for (uint64_t item = 1; item <= 9; item++) priced(scorebook_kit_key(MODEL), item, item);
    check_price(test, MODEL, 9, SCOREBOOK_FROM_JOB);
}

static void t_the_largest_prices(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    for (uint64_t item = 1; item <= 10; item++) priced(scorebook_kit_key(MODEL), item, UINT64_MAX);
    check_price(test, MODEL, UINT64_MAX, SCOREBOOK_FROM_CELL);
}

CTEST_SUITE("scorebook_expect",
            {"the_ninth_of_ten_prices", t_the_ninth_of_ten_prices},
            {"few_pieces_take_the_highest_of_the_job", t_few_pieces_take_the_highest_of_the_job},
            {"a_price_of_nothing_is_not_known", t_a_price_of_nothing_is_not_known},
            {"the_largest_prices", t_the_largest_prices})
