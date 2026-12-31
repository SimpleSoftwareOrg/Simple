#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/recipes_drained/tests/recipes_drained_bench.h"

enum { NOW = 1800000000, NIGHT = DRAINED_BENCH_NIGHT };

static void one_night(int32_t night, int32_t drinks_milli) {
    drained_bench_sold_line(night, DRAINED_BENCH_GIN_TONIC, drinks_milli, 160000);
    drained_bench_sold_line(night, DRAINED_BENCH_TICKET, 3000, 3000);
    drained_bench_night_sold(night, NOW);
}

static void t_the_module_is_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, recipes_drained_module.name, "recipes.drained");
    CHECK_EQ_U64(test, recipes_drained_module.state_bytes, 10400);
    CHECK_EQ_U64(test, recipes_drained_module.handler_count, 8);
    CHECK_EQ_U64(test, recipes_drained_module.selectors[0].fold_count, 9);
    CHECK_EQ_U64(test, recipes_drained_module.read_count, 3);
    CHECK_EQ_U64(test, recipes_drained_module.handlers[0].emits[0].most, 4);
    CHECK_EQ_STR(test, recipes_drained_clock_probe.selector, "recipes.drained");
}

static void t_a_sold_night_is_sent_with_its_stock_gross_and_entries(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    clock_wake wake;
    drained_bench_reset();
    drained_bench_menu();
    one_night(NIGHT, 20000);
    CHECK_EQ_U64(test, drained_bench_book()->nights[recipes_drained_slot(NIGHT)].pending, 1);
    CHECK(test, drained_bench_wake(drained_bench_handle(1, NOW), &wake));
    CHECK_EQ_U64(test, wake.after_s, 1);
    const drained_bench_run *got = drained_bench_tick(NOW);
    CHECK_EQ_U64(test, drained_bench_sent(got), 1);
    CHECK(test, drained_bench_night(got, 0, &head, &first));
    CHECK_EQ_I64(test, head.night, NIGHT);
    CHECK_EQ_U64(test, head.count, 2);
    CHECK_EQ_U64(test, head.flags + head.gen, 0);
    CHECK_EQ_I64(test, head.gross_cents, 163000);
    CHECK_EQ_I64(test, head.entries_milli, 3000);
    CHECK_EQ_U64(test, first.stock, DRAINED_BENCH_GIN);
    CHECK_EQ_U64(test, first.unit, RECIPES_UNIT_ML);
    CHECK_EQ_I64(test, first.amount_milli, 1000000);
}

static void t_a_sent_night_is_not_sent_again_unchanged(ctest_t *test) {
    clock_wake wake;
    drained_bench_reset();
    drained_bench_menu();
    one_night(NIGHT, 20000);
    CHECK_EQ_U64(test, drained_bench_sent(drained_bench_tick(NOW)), 1);
    CHECK_EQ_U64(test, drained_bench_book()->nights[recipes_drained_slot(NIGHT)].pending, 0);
    CHECK_EQ_U64(test, drained_bench_sent(drained_bench_tick(NOW + 1)), 0);
    CHECK(test, !drained_bench_wake(drained_bench_tick(NOW + 2), &wake));
}

static void t_new_sales_send_the_night_again(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    drained_bench_reset();
    drained_bench_menu();
    one_night(NIGHT, 20000);
    (void)drained_bench_tick(NOW);
    one_night(NIGHT, 40000);
    const drained_bench_run *got = drained_bench_tick(NOW + 60);
    CHECK(test, drained_bench_night(got, 0, &head, &first));
    CHECK(test, first.amount_milli == 3000000 && drained_bench_book()->resent == 1);
}

static void sent_nights(uint32_t nights) {
    drained_bench_reset();
    drained_bench_menu();
    for (uint32_t night = 0; night < nights; night++) one_night(NIGHT + (int32_t)night, 20000);
    while (drained_bench_sent(drained_bench_tick(NOW)) > 0u) continue;
}

static void t_a_recipe_edit_resends_the_affected_nights_after_the_quiet_time(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    clock_wake wake;
    sent_nights(2);
    drained_bench_sold_line(NIGHT + 2, DRAINED_BENCH_TICKET, 5000, 5000);
    drained_bench_night_sold(NIGHT + 2, NOW);
    (void)drained_bench_tick(NOW);
    drained_bench_recipes()->recipes[0].parts[0].amount_milli = 40000;
    drained_bench_change(RECIPES_RECIPE_SET, DRAINED_BENCH_GIN_TONIC, NOW + 100);
    CHECK(test, drained_bench_wake(drained_bench_handle(2, NOW + 100), &wake) && wake.after_s == 60);
    CHECK_EQ_U64(test, drained_bench_sent(drained_bench_tick(NOW + 159)), 0);
    const drained_bench_run *got = drained_bench_tick(NOW + 160);
    CHECK_EQ_U64(test, drained_bench_sent(got), 2);
    CHECK(test, drained_bench_night(got, 0, &head, &first) && head.night == NIGHT && first.amount_milli == 800000);
    CHECK(test, drained_bench_night(got, 1, &head, &first) && head.night == NIGHT + 1 && head.gen == 1 && head.settled_gen == 1);
    CHECK_EQ_U64(test, drained_bench_book()->settled_gen, 1);
    CHECK_EQ_U64(test, drained_bench_sent(drained_bench_tick(NOW + 200)), 0);
}

static void t_a_size_edit_resends_the_nights_whose_products_use_the_stock(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    sent_nights(1);
    drained_bench_sold_line(NIGHT + 1, DRAINED_BENCH_TICKET, 5000, 5000);
    drained_bench_night_sold(NIGHT + 1, NOW);
    (void)drained_bench_tick(NOW);
    drained_bench_recipes()->sizes[0].unit = RECIPES_UNIT_PIECE;
    drained_bench_change(RECIPES_SIZE_SET, DRAINED_BENCH_GIN, NOW);
    const drained_bench_run *got = drained_bench_tick(NOW + 60);
    CHECK_EQ_U64(test, drained_bench_sent(got), 1);
    CHECK(test, drained_bench_night(got, 0, &head, &first) && head.night == NIGHT && first.unit == RECIPES_UNIT_PIECE);
}

static void t_resends_are_bounded_per_wake_and_settle_on_the_last(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    clock_wake wake;
    sent_nights(10);
    drained_bench_recipes()->recipe_count = 0;
    drained_bench_change(RECIPES_RECIPE_DROPPED, DRAINED_BENCH_GIN_TONIC, NOW);
    const drained_bench_run *got = drained_bench_tick(NOW + 60);
    CHECK_EQ_U64(test, drained_bench_sent(got), 4);
    CHECK(test, drained_bench_night(got, 3, &head, &first) && head.settled_gen == 0);
    CHECK(test, drained_bench_wake(got, &wake) && wake.after_s == 1);
    CHECK_EQ_U64(test, drained_bench_sent(drained_bench_tick(NOW + 61)), 4);
    got = drained_bench_tick(NOW + 62);
    CHECK_EQ_U64(test, drained_bench_sent(got), 2);
    CHECK(test, drained_bench_night(got, 1, &head, &first) && head.settled_gen == 1 && head.count == 0);
    CHECK(test, !drained_bench_wake(drained_bench_tick(NOW + 63), &wake));
}

static void t_a_night_beyond_the_window_stays_as_sent(ctest_t *test) {
    sent_nights(2);
    drained_bench_sold()->latest = NIGHT + RECIPES_SOLD_NIGHTS;
    drained_bench_change(RECIPES_RECIPE_DROPPED, DRAINED_BENCH_GIN_TONIC, NOW);
    const drained_bench_run *got = drained_bench_tick(NOW + 60);
    recipes_night_drained head;
    recipes_drained_stock first;
    CHECK_EQ_U64(test, drained_bench_sent(got), 1);
    CHECK(test, drained_bench_night(got, 0, &head, &first) && head.night == NIGHT + 1);
    CHECK_EQ_U64(test, drained_bench_book()->nights[recipes_drained_slot(NIGHT)].sent_gen, 0);
}

static void t_lost_changes_resend_every_sent_night(ctest_t *test) {
    sent_nights(2);
    for (uint32_t change = 0; change <= RECIPES_DRAINED_CHANGES; change++) drained_bench_change(RECIPES_RECIPE_DROPPED, 999, NOW);
    CHECK_EQ_U64(test, drained_bench_sent(drained_bench_tick(NOW + 60)), 2);
    sent_nights(2);
    for (uint32_t change = 0; change < RECIPES_DRAINED_CHANGES; change++) drained_bench_change(RECIPES_RECIPE_DROPPED, 999, NOW);
    CHECK_EQ_U64(test, drained_bench_sent(drained_bench_tick(NOW + 60)), 0);
}

static void t_older_and_malformed_sales_are_not_taken(ctest_t *test) {
    sent_nights(1);
    drained_bench_night_sold(NIGHT - RECIPES_SOLD_NIGHTS, NOW);
    CHECK_EQ_U64(test, drained_bench_book()->nights[recipes_drained_slot(NIGHT)].night, NIGHT);
    CHECK_EQ_U64(test, drained_bench_book()->nights[recipes_drained_slot(NIGHT)].pending, 0);
    drained_bench_night_sold(MIX_NIGHT_MIN - 1, NOW);
    CHECK_EQ_U64(test, drained_bench_book()->refused, 1);
}

static void beer_night(void) {
    drained_bench_reset();
    drained_bench_menu();
    drained_bench_sold_line(NIGHT, DRAINED_BENCH_BEER, 30000, 90000);
    drained_bench_sold_line(NIGHT, DRAINED_BENCH_TICKET, 3000, 3000);
    drained_bench_night_sold(NIGHT, NOW);
}

static void t_a_product_its_own_article_restocks_drains_one_piece_a_sale(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    beer_night();
    drained_bench_article(DRAINED_BENCH_BEER, 24000, NOW);
    const drained_bench_run *got = drained_bench_tick(NOW);
    CHECK(test, drained_bench_night(got, 0, &head, &first));
    CHECK_EQ_U64(test, head.count, 1);
    CHECK_EQ_U64(test, head.flags, 0);
    CHECK_EQ_U64(test, first.stock, DRAINED_BENCH_BEER);
    CHECK_EQ_U64(test, first.unit, RECIPES_UNIT_PIECE);
    CHECK_EQ_I64(test, first.amount_milli, 30000);
}

static void t_a_recipe_wins_over_the_products_own_article(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    beer_night();
    drained_bench_article(DRAINED_BENCH_BEER, 24000, NOW);
    drained_bench_recipe(DRAINED_BENCH_BEER, DRAINED_BENCH_GIN, 1000);
    const drained_bench_run *got = drained_bench_tick(NOW);
    CHECK(test, drained_bench_night(got, 0, &head, &first));
    CHECK_EQ_U64(test, head.count, 1);
    CHECK_EQ_U64(test, first.stock, DRAINED_BENCH_GIN);
    CHECK_EQ_I64(test, first.amount_milli, 30000);
}

static void t_a_new_article_resends_the_nights_that_sold_its_product(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    clock_wake wake;
    beer_night();
    const drained_bench_run *got = drained_bench_tick(NOW);
    CHECK(test, drained_bench_night(got, 0, &head, &first) && head.count == 0);
    drained_bench_article(DRAINED_BENCH_TONIC, 24000, NOW);
    CHECK_EQ_U64(test, drained_bench_sent(drained_bench_tick(NOW + 60)), 0);
    drained_bench_article(DRAINED_BENCH_BEER, 24000, NOW + 100);
    CHECK(test, !drained_bench_wake(drained_bench_handle(7, NOW + 100), &wake));
    got = drained_bench_tick(NOW + 160);
    CHECK(test, drained_bench_night(got, 0, &head, &first));
    CHECK(test, head.count == 1 && first.stock == DRAINED_BENCH_BEER && first.amount_milli == 30000);
}

static void t_an_article_resends_the_nights_whose_recipes_use_it(ctest_t *test) {
    recipes_night_drained head;
    recipes_drained_stock first;
    beer_night();
    drained_bench_recipe(DRAINED_BENCH_BEER, DRAINED_BENCH_WINE, 90000);
    const drained_bench_run *got = drained_bench_tick(NOW);
    CHECK(test, drained_bench_night(got, 0, &head, &first));
    CHECK(test, first.stock == DRAINED_BENCH_WINE && first.unit == 0);
    drained_bench_article(DRAINED_BENCH_WINE, 750000, NOW + 100);
    got = drained_bench_tick(NOW + 160);
    CHECK(test, drained_bench_night(got, 0, &head, &first));
    CHECK(test, first.stock == DRAINED_BENCH_WINE && first.unit == RECIPES_UNIT_ML);
    CHECK_EQ_I64(test, first.amount_milli, 2700000);
}

static uint8_t flags_with(uint32_t products) {
    recipes_night_drained head = {0};
    recipes_drained_stock first;
    drained_bench_reset();
    drained_bench_menu();
    drained_bench_sold_line(NIGHT, DRAINED_BENCH_GIN_TONIC, 1000, 1000);
    for (uint32_t index = 1; index < products; index++) drained_bench_sold_line(NIGHT, 5000u + index, 1000, 100);
    drained_bench_night_sold(NIGHT, NOW);
    if (!drained_bench_night(drained_bench_tick(NOW), 0, &head, &first) || head.count != 2) return UINT8_MAX;
    return head.flags;
}

static void t_a_night_with_the_most_products_is_incomplete(ctest_t *test) {
    CHECK_EQ_U64(test, flags_with(RECIPES_SOLD_PRODUCTS - 1), 0);
    CHECK_EQ_U64(test, flags_with(RECIPES_SOLD_PRODUCTS), RECIPES_DRAINED_PARTIAL);
}

CTEST_SUITE("recipes_drained", {"the_module_is_pinned", t_the_module_is_pinned},
            {"a_sold_night_is_sent_with_its_stock_gross_and_entries", t_a_sold_night_is_sent_with_its_stock_gross_and_entries},
            {"a_sent_night_is_not_sent_again_unchanged", t_a_sent_night_is_not_sent_again_unchanged},
            {"new_sales_send_the_night_again", t_new_sales_send_the_night_again},
            {"a_recipe_edit_resends_the_affected_nights_after_the_quiet_time",
             t_a_recipe_edit_resends_the_affected_nights_after_the_quiet_time},
            {"a_size_edit_resends_the_nights_whose_products_use_the_stock", t_a_size_edit_resends_the_nights_whose_products_use_the_stock},
            {"resends_are_bounded_per_wake_and_settle_on_the_last", t_resends_are_bounded_per_wake_and_settle_on_the_last},
            {"a_night_beyond_the_window_stays_as_sent", t_a_night_beyond_the_window_stays_as_sent},
            {"lost_changes_resend_every_sent_night", t_lost_changes_resend_every_sent_night},
            {"older_and_malformed_sales_are_not_taken", t_older_and_malformed_sales_are_not_taken},
            {"a_product_its_own_article_restocks_drains_one_piece_a_sale", t_a_product_its_own_article_restocks_drains_one_piece_a_sale},
            {"a_recipe_wins_over_the_products_own_article", t_a_recipe_wins_over_the_products_own_article},
            {"a_new_article_resends_the_nights_that_sold_its_product", t_a_new_article_resends_the_nights_that_sold_its_product},
            {"a_night_with_the_most_products_is_incomplete", t_a_night_with_the_most_products_is_incomplete},
            {"an_article_resends_the_nights_whose_recipes_use_it", t_an_article_resends_the_nights_whose_recipes_use_it})
