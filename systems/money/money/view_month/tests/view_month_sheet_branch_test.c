#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { BRANCH_FIRST = 20819, BRANCH_JAN1 = 20819, BRANCH_JAN3 = 20821, BRANCH_JAN4 = 20822,
       BRANCH_JAN5 = 20823, BRANCH_JAN14 = 20832 };

static void branch_test_one_night(costs_month *month, int32_t day) {
    month->n_nights = 1;
    month->night[0] = (costs_month_night){.final = true, .day = day, .took_place = true, .income_state = COSTS_NIGHT_SALES_KNOWN,
                                          .left_known = true};
}

static void t_a_loss_is_lead(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->n_with_income = 1;
    month->left_cents = -123450;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"good\":[]"));
    CHECK(test, view_month_test_says(json, "\"lead\":[{\"amount\":\"\xE2\x88\x92" "1,234.50\xC2\xA0\xE2\x82\xAC\","
                                             "\"text\":\"is the loss of January.\"}]"));
    CHECK(test, view_month_test_says(json, "\"last\":[{\"name\":\"Stays\","
                                             "\"amount\":\"\xE2\x88\x92" "1,234.50\xC2\xA0\xE2\x82\xAC\"}]"));
}

static void t_a_loss_so_far_says_so(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->n_with_income = 1;
    month->left_cents = -500;
    month->open = true;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "is the loss of January so far."));
    CHECK(test, view_month_test_says(json, "\"name\":\"Stays so far\""));
}

static void t_a_closed_month_says_stays(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->n_with_income = 1;
    month->left_cents = 100000;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"good\":[{\"amount\":\"1,000.00\xC2\xA0\xE2\x82\xAC\","
                                             "\"text\":\"stays from January.\"}]"));
    CHECK(test, view_month_test_says(json, "\"last\":[{\"name\":\"Stays\","
                                             "\"amount\":\"1,000.00\xC2\xA0\xE2\x82\xAC\"}]"));
    CHECK(test, !view_month_test_says(json, "so far"));
}

static void t_not_begun(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->begun = false;
    month->has_lines = false;
    month->left_known = false;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"wait\":[{\"text\":\"January has not begun.\"}]"));
    CHECK(test, view_month_test_says(json, "\"good\":[]"));
    CHECK(test, view_month_test_says(json, "\"lead\":[]"));
    CHECK(test, view_month_test_says(json, "\"rows\":[]"));
}

static void t_no_line_entered(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->has_lines = false;
    month->left_known = false;
    month->n_with_income = 1;
    month->gross_cents = 240000;
    month->net_cents = 200000;
    branch_test_one_night(month, BRANCH_JAN1);
    month->night[0].gross_cents = 240000;
    month->night[0].net_cents = 200000;
    month->night[0].left_known = false;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"wait\":[]"));
    CHECK(test, view_month_test_says(json, "\"name\":\"Came in, 1 night, without VAT\""));
    CHECK(test, view_month_test_says(json, "\"amount\":\"2,000.00\xC2\xA0\xE2\x82\xAC\",\"about\":[{\"text\":\"2,400.00\xC2\xA0\xE2\x82\xAC with VAT\"}]"));
    CHECK(test, !view_month_test_says(json, "not known"));
}

static void t_vat_missing(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->net_known = false;
    month->left_known = false;
    month->n_with_income = 2;
    month->gross_cents = 1200000;
    branch_test_one_night(month, BRANCH_JAN1);
    month->night[0].income_state = COSTS_NIGHT_SALES_NO_VAT;
    month->night[0].gross_cents = 560833;
    month->night[0].cost_cents = 171100;
    month->night[0].left_known = false;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"name\":\"Came in, 2 nights, with VAT\""));
    CHECK(test, view_month_test_says(json, "\"amount\":\"12,000.00\xC2\xA0\xE2\x82\xAC\",\"about\":[{\"text\":\"the VAT is not entered\"}]"));
    CHECK(test, view_month_test_says(json, "\"about\":[{\"text\":\"5,608.33\xC2\xA0\xE2\x82\xAC with VAT less "
                                             "1,711.00\xC2\xA0\xE2\x82\xAC\"}]"));
    CHECK(test, view_month_test_says(json, "What stays from January is not known yet."));
}

static void t_goods_not_known(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->n_with_income = 1;
    month->goods.known = false;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "{\"name\":\"Goods used\",\"amount\":\"\",\"about\":[{\"text\":\"by recipe\"}],"
                                             "\"warn\":[],\"gap\":[{\"text\":\"not known\"}]}"));
}

static const char *branch_test_goods_part(uint32_t items, uint32_t products, uint32_t nights) {
    costs_month *month;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->n_with_income = 1;
    month->goods.items_without_price = items;
    month->goods.products_without_recipe = products;
    month->goods.nights_without = nights;
    return view_month_test_written(BRANCH_FIRST);
}

static void t_goods_items_without_price_alone(ctest_t *test) {
    CHECK(test, view_month_test_says(branch_test_goods_part(3, 0, 0),
                                     "\"about\":[{\"text\":\"by recipe, 3 items have no price, it can become more\"}]"));
}

static void t_goods_products_without_recipe_alone(ctest_t *test) {
    CHECK(test, view_month_test_says(branch_test_goods_part(0, 2, 0),
                                     "\"about\":[{\"text\":\"by recipe, 2 products have no recipe, it can become more\"}]"));
}

static void t_goods_nights_without_alone(ctest_t *test) {
    CHECK(test, view_month_test_says(branch_test_goods_part(0, 0, 1),
                                     "\"warn\":[{\"text\":\"1 night is not counted\"}]"));
}

static const char *branch_test_goods_left(costs_month_goods goods) {
    costs_month *month;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->n_with_income = 1;
    month->left_cents = 100000;
    month->has_lines = true;
    month->estimated = true;
    month->goods = goods;
    return view_month_test_written(BRANCH_FIRST);
}

static void branch_test_in_part(ctest_t *test, costs_month_goods goods, const char *named) {
    const char *json = branch_test_goods_left(goods);
    CHECK(test, view_month_test_says(json, "\"good\":[]"));
    CHECK(test, view_month_test_says(json, "known so far, it can become less"));
    CHECK(test, view_month_test_says(json, "\"name\":\"Stays, known so far\""));
    CHECK(test, view_month_test_says(json, named));
}

static void t_all_units_covered_ends_known_so_far(ctest_t *test) {
    const char *json = branch_test_goods_left((costs_month_goods){.net_cents = 900, .units_sold = 52, .units_covered = 52, .known = true});
    CHECK(test, view_month_test_says(json, "by recipe, for all 52 products sold\""));
    CHECK(test, view_month_test_says(json, "\"good\":[{") && !view_month_test_says(json, "so far"));
    json = branch_test_goods_left((costs_month_goods){.known = true});
    CHECK(test, view_month_test_says(json, "by recipe, no products sold\"") && !view_month_test_says(json, "so far"));
}

static void t_a_part_of_the_goods_keeps_the_month_known_so_far(ctest_t *test) {
    costs_month_goods goods = {.net_cents = 900, .units_sold = 52, .units_covered = 38, .known = true};
    branch_test_in_part(test, goods, "by recipe, for 38 of 52 products sold, it can become more\"");
    goods.products_without_recipe = 2;
    branch_test_in_part(test, goods, "by recipe, for 38 of 52 products sold, 2 products have no recipe, it can become more\"");
    goods = (costs_month_goods){.net_cents = 900, .units_sold = 52, .units_covered = 52, .nights_without = 2, .known = true};
    branch_test_in_part(test, goods, "by recipe, for 52 products sold, it can become more\"");
    branch_test_in_part(test, goods, "2 nights are not counted");
    goods = (costs_month_goods){.net_cents = 900, .units_sold = 1, .units_covered = 1, .items_without_price = 1, .known = true};
    branch_test_in_part(test, goods, "by recipe, for 1 product sold, 1 item has no price, it can become more\"");
}

static void t_no_product_covered_shows_no_amount(ctest_t *test) {
    costs_month_goods goods = {.units_sold = 7, .products_without_recipe = 1};
    branch_test_in_part(test, goods, "\"name\":\"Goods used\",\"amount\":\"\","
                                     "\"about\":[{\"text\":\"by recipe, for 0 of 7 products sold, 1 product has no recipe\"}]");
    branch_test_in_part(test, goods, "\"gap\":[{\"text\":\"not known\"}]");
}

static void t_four_and_more_incomplete_nights(ctest_t *test) {
    costs_month *month;
    const char *json;
    uint32_t index = 0;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->n_nights = 5;
    while (index < 5) {
        month->night[index] = (costs_month_night){.final = true, .day = BRANCH_JAN1 + (int32_t)index, .left_known = false,
                                                  .took_place = true};
        index++;
    }
    month->night[2].reasons = COSTS_NIGHT_LEFT_NO_SALES;
    month->night[3].reasons = COSTS_NIGHT_LEFT_NO_VAT;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"Sunday 3 January is not complete: no income is known.\""));
    CHECK(test, view_month_test_says(json, "\"Monday 4 January is not complete: the VAT is not entered.\""));
    CHECK(test, view_month_test_says(json, "\"Tuesday 5 January is not complete: not all can be counted.\""));
    CHECK(test, view_month_test_says(json, "\"2 more nights are not complete.\""));
    CHECK(test, !view_month_test_says(json, "\"Friday 1 January is not complete"));
}

static void t_two_and_three_events_on_a_day(ctest_t *test) {
    costs_month *month;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    branch_test_one_night(month, BRANCH_JAN1);
    view_month_test_event(1, BRANCH_JAN1, "Alpha");
    view_month_test_event(2, BRANCH_JAN1, "Beta");
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"event\":\"Alpha, Beta\""));
    view_month_test_event(3, BRANCH_JAN1, "Gamma");
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"event\":\"Alpha, Beta and 1 more\""));
    view_month_test_event_cancel(2);
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"event\":\"Alpha, Gamma\""));
}

static void t_a_day_without_a_night(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    branch_test_one_night(month, BRANCH_JAN1);
    month->night[0].took_place = false;
    month->night[0].income_state = COSTS_NIGHT_SALES_ABSENT;
    month->night[0].left_known = false;
    month->night[0].reasons = COSTS_NIGHT_LEFT_NO_SALES;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"event\":\"nothing took place that day\""));
    CHECK(test, view_month_test_says(json, "\"about\":[{\"text\":\"no income is known\"}]"));
    CHECK(test, view_month_test_says(json, "\"open\":[{\"text\":\"not known\"}]"));
}

static void t_an_unknown_monthly_row(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    (void)view_month_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    month->row[0] = (costs_night_row){.line = 1, .known = false, .why = COSTS_WHY_NO_RATE};
    month->n_rows = 1;
    month->n_unknown_rows = 1;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "{\"name\":\"Rent\",\"how\":\"there is no rate for this month\","
                                             "\"amount\":\"not known yet\"}"));
    CHECK(test, view_month_test_says(json, "\"short\":[]"));
    CHECK(test, view_month_test_says(json, "\"total\":[{\"name\":\"Known so far\",\"amount\":\"0.00\xC2\xA0\xE2\x82\xAC\"}]"));
}

static void t_a_line_outside_the_book_has_no_name(ctest_t *test) {
    costs_month *month;
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    (void)view_month_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    month->row[0] = (costs_night_row){.line = 9, .cents = 100, .known = true};
    month->n_rows = 1;
    month->below[0] = (costs_month_below){.line = 10, .cents = 200, .known = true};
    month->n_below = 1;
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"name\":\"A cost without a name\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"A cost without a name\",\"how\":\"every month\",\"amount\":\"1.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"how\":\"an investment\",\"amount\":\"2.00\xC2\xA0\xE2\x82\xAC\""));
}

static void t_no_monthly_row_means_no_total(ctest_t *test) {
    const char *json;
    view_month_test_reset(BRANCH_FIRST);
    json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"costs\":[]"));
    CHECK(test, !view_month_test_says(json, "\"Together"));
}

static void branch_test_gap(ctest_t *test, uint8_t gaps) {
    costs_month *month;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    month->gaps = gaps;
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST),
                                     "More than can be counted in one month."));
}

static void t_overflow_note(ctest_t *test) {
    branch_test_gap(test, COSTS_MONTH_GAP_OVERFLOW);
    branch_test_gap(test, COSTS_MONTH_GAP_LIMIT);
}

static void branch_test_cap_month(costs_month *month) {
    uint32_t index = 0;
    (void)view_month_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    while (index < 31) {
        month->night[index].day = BRANCH_JAN1 + (int32_t)index;
        month->night[index].took_place = true;
        month->night[index].final = true;
        index++;
    }
    index = 0;
    while (index < 48) {
        month->row[index] = (costs_night_row){.line = 1, .cents = 100, .known = true};
        month->below[index] = (costs_month_below){.line = 1, .cents = 100, .known = true};
        index++;
    }
}

static void t_counts_above_their_caps_are_cut(ctest_t *test) {
    costs_month *month;
    bool accepted = false;
    uint32_t edge = 0;
    uint32_t over = 0;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    branch_test_cap_month(month);
    month->n_nights = 31;
    month->n_rows = 48;
    month->n_below = 48;
    edge = view_month_test_collect(BRANCH_FIRST, &accepted);
    CHECK(test, accepted);
    CHECK(test, edge > 0 && edge <= 65488);
    month->n_nights = 32;
    month->n_rows = 49;
    month->n_below = 49;
    over = view_month_test_collect(BRANCH_FIRST, &accepted);
    CHECK(test, accepted);
    CHECK_EQ_U64(test, over, edge);
}

CTEST_SUITE("view_month_sheet_branch",
            {"a_loss_is_lead", t_a_loss_is_lead},
            {"a_loss_so_far_says_so", t_a_loss_so_far_says_so},
            {"a_closed_month_says_stays", t_a_closed_month_says_stays},
            {"not_begun", t_not_begun},
            {"no_line_entered", t_no_line_entered},
            {"vat_missing", t_vat_missing},
            {"goods_not_known", t_goods_not_known},
            {"goods_items_without_price_alone", t_goods_items_without_price_alone},
            {"goods_products_without_recipe_alone", t_goods_products_without_recipe_alone},
            {"goods_nights_without_alone", t_goods_nights_without_alone},
            {"all_units_covered_ends_known_so_far", t_all_units_covered_ends_known_so_far},
            {"a_part_of_the_goods_keeps_the_month_known_so_far", t_a_part_of_the_goods_keeps_the_month_known_so_far},
            {"no_product_covered_shows_no_amount", t_no_product_covered_shows_no_amount},
            {"four_and_more_incomplete_nights", t_four_and_more_incomplete_nights},
            {"two_and_three_events_on_a_day", t_two_and_three_events_on_a_day},
            {"a_day_without_a_night", t_a_day_without_a_night},
            {"an_unknown_monthly_row", t_an_unknown_monthly_row},
            {"a_line_outside_the_book_has_no_name", t_a_line_outside_the_book_has_no_name},
            {"no_monthly_row_means_no_total", t_no_monthly_row_means_no_total},
            {"overflow_note", t_overflow_note},
            {"counts_above_their_caps_are_cut", t_counts_above_their_caps_are_cut})
