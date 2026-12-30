#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_keep/tests/supply_keep_kit.h"

enum { RUNS = 60, MOST = 420, FEWEST = 100, DAY = 20820, DAYS = 500, LATE_BY = 60, SEED = 11, NO_PRICE = -1, ALL = SUPPLY_KEEP_PRICES };

typedef struct told_price {
    int32_t day;
    int32_t cents;
} told_price;

static const char eik[] = "175000001";
static told_price told[MOST];
static uint32_t told_count;
static uint32_t dice;

static int32_t roll(int32_t sides) {
    dice ^= dice << 13;
    dice ^= dice >> 17;
    dice ^= dice << 5;
    return (int32_t)(dice % (uint32_t)sides);
}

static void start(void) {
    supply_keep_kit_reset();
    told_count = 0;
    kit_supplier(eik, "First");
    kit_article_set(&(kit_article){.eik = eik, .code = "B-07", .unit = SUPPLY_UNIT_ML, .pack_milli = 700000});
}

static void tell(int32_t day, uint8_t source, int32_t cents) {
    told[told_count] = (told_price){day, cents};
    told_count++;
    if (source == SUPPLY_SOURCE_LIST) {
        kit_prices(eik, day, &(kit_row){.code = "B-07", .cents = cents, .vat_permille = 200}, 1);
    } else {
        supply_keep_kit_lines(eik, day, &(kit_line){.code = "B-07", .quantity_milli = 1000, .cents = cents, .unit = INVOICES_UNIT_PACK}, 1);
    }
}

static int32_t true_cents(int32_t day) {
    told_price best = {0, NO_PRICE};
    for (uint32_t index = 0; index < told_count; index++) {
        if (told[index].day <= day && told[index].day >= best.day) best = told[index];
    }
    return best.cents;
}

static bool day_is_right(int32_t day) {
    const supply_article *article = kit_find(eik, "B-07");
    const supply_price *price = supply_book_price_on(article, day);
    const int32_t cents = true_cents(day);
    if (supply_book_price_left(article, day) != (price == NULL && cents != NO_PRICE)) return false;
    return price == NULL || price->net_pack_cents == cents;
}

static uint32_t wrong_days(void) {
    uint32_t wrong = 0;
    for (int32_t day = DAY - LATE_BY - 2; day < DAY + DAYS + 2; day++) wrong += day_is_right(day) ? 0 : 1;
    return wrong;
}

static void fill(uint32_t prices) {
    start();
    for (uint32_t index = 0; index < prices; index++) tell(DAY + (int32_t)index, SUPPLY_SOURCE_LIST, 100 + (int32_t)index);
}

static void t_a_day_before_the_first_price_ever_has_no_price_that_left(ctest_t *test) {
    fill(ALL + 1);
    CHECK(test, !supply_book_price_left(kit_find(eik, "B-07"), DAY - 1));
    CHECK(test, supply_book_price_left(kit_find(eik, "B-07"), DAY));
    CHECK_EQ_U64(test, wrong_days(), 0);
}

static void t_a_late_price_older_than_all_others_moves_the_first_day_back(ctest_t *test) {
    fill(ALL);
    tell(DAY - 5, SUPPLY_SOURCE_INVOICE, 7);
    CHECK(test, !supply_book_price_left(kit_find(eik, "B-07"), DAY - 6));
    CHECK(test, supply_book_price_left(kit_find(eik, "B-07"), DAY - 5));
    CHECK_EQ_U64(test, wrong_days(), 0);
}

static void t_a_corrected_price_that_already_left_keeps_the_first_day(ctest_t *test) {
    fill(ALL + 3);
    tell(DAY + 1, SUPPLY_SOURCE_LIST, 55);
    CHECK_EQ_U64(test, kit_find(eik, "B-07")->left_from, DAY);
    CHECK_EQ_U64(test, kit_find(eik, "B-07")->prices_left, 4);
    CHECK_EQ_U64(test, wrong_days(), 0);
}

static void t_two_prices_of_one_day_may_part(ctest_t *test) {
    fill(ALL);
    tell(DAY, SUPPLY_SOURCE_INVOICE, 9);
    CHECK_EQ_U64(test, kit_find(eik, "B-07")->prices_left, 1);
    CHECK(test, !supply_book_price_left(kit_find(eik, "B-07"), DAY));
    CHECK_EQ_U64(test, wrong_days(), 0);
    tell(DAY + ALL, SUPPLY_SOURCE_LIST, 8);
    CHECK(test, supply_book_price_left(kit_find(eik, "B-07"), DAY));
    CHECK_EQ_U64(test, wrong_days(), 0);
}

static void t_every_day_of_random_histories_is_right_or_said(ctest_t *test) {
    dice = SEED;
    for (uint32_t run = 0; run < RUNS; run++) {
        start();
        for (int32_t left = FEWEST + roll(MOST - FEWEST); left > 0; left--) {
            const int32_t early = roll(20) == 0 ? roll(LATE_BY) : 0;
            tell(DAY + roll(DAYS) - early, roll(2) == 0 ? SUPPLY_SOURCE_LIST : SUPPLY_SOURCE_INVOICE, 1 + roll(500));
        }
        CHECK_EQ_U64(test, wrong_days(), 0);
    }
}

CTEST_SUITE("supply_keep_left",
            {"a_day_before_the_first_price_ever_has_no_price_that_left", t_a_day_before_the_first_price_ever_has_no_price_that_left},
            {"a_late_price_older_than_all_others_moves_the_first_day_back", t_a_late_price_older_than_all_others_moves_the_first_day_back},
            {"a_corrected_price_that_already_left_keeps_the_first_day", t_a_corrected_price_that_already_left_keeps_the_first_day},
            {"two_prices_of_one_day_may_part", t_two_prices_of_one_day_may_part},
            {"every_day_of_random_histories_is_right_or_said", t_every_day_of_random_histories_is_right_or_said})
