#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { COUNT_FIRST = 20819 };

static costs_month *count_test_month(void) {
    costs_month *month;
    view_month_test_reset(COUNT_FIRST);
    month = view_month_test_month();
    month->gross_cents = 100;
    month->net_cents = 100;
    return month;
}

static void count_test_came_in(ctest_t *test, uint32_t count, const char *expected) {
    costs_month *month;
    month = count_test_month();
    month->n_with_income = count;
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), expected));
}

static void count_test_nights(ctest_t *test, uint32_t count, const char *expected) {
    costs_month *month;
    month = count_test_month();
    month->n_incomplete = count;
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), expected));
}

static const char *count_test_goods(uint32_t items, uint32_t products, uint32_t nights) {
    costs_month *month;
    month = count_test_month();
    month->goods.items_without_price = items;
    month->goods.products_without_recipe = products;
    month->goods.nights_without = nights;
    return view_month_test_written(COUNT_FIRST);
}

static void count_test_unknown(ctest_t *test, uint32_t unknown, const char *expected) {
    costs_month *month;
    month = count_test_month();
    month->n_unknown_rows = unknown;
    for (uint32_t index = 0; index < unknown; index++) month->row[index] = (costs_night_row){.line = index + 1u, .known = false};
    month->n_rows = unknown;
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), expected));
}

static void count_test_more(ctest_t *test, uint32_t total, const char *expected) {
    costs_month *month;
    uint32_t index = 0;
    month = count_test_month();
    month->n_nights = total;
    while (index < total) {
        month->night[index] = (costs_month_night){.final = true, .day = COUNT_FIRST + (int32_t)index, .left_known = false,
                                                 .missing = 1, .took_place = true};
        index++;
    }
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), expected));
}

static void count_test_to_come(ctest_t *test, uint32_t count, const char *expected) {
    costs_month *month;
    month = count_test_month();
    month->n_to_come = count;
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), expected));
}

static void t_what_is_entered_for_later_days_is_said_apart(ctest_t *test) {
    costs_month *month;
    month = count_test_month();
    month->has_lines = true;
    CHECK(test, !view_month_test_says(view_month_test_written(COUNT_FIRST), "later days"));
    month->ahead_cents = 30000;
    month->ahead_below_cents = 90000;
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), "is entered for later days and not in it yet."));
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), "Investments of "));
    month->has_lines = false;
    CHECK(test, !view_month_test_says(view_month_test_written(COUNT_FIRST), "later days"));
}

static void count_test_missing(ctest_t *test, uint32_t missing, const char *expected) {
    costs_month *month;
    month = count_test_month();
    month->n_nights = 1;
    month->night[0] = (costs_month_night){.final = true, .day = COUNT_FIRST, .left_known = false, .missing = missing,
                                          .took_place = true};
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), expected));
}

static void t_one_and_two_of_each_count(ctest_t *test) {
    count_test_came_in(test, 1, "\"name\":\"Came in, 1 night, without VAT\"");
    count_test_came_in(test, 2, "\"name\":\"Came in, 2 nights, without VAT\"");
    count_test_nights(test, 1, "\"warn\":[{\"text\":\"1 night is not complete\"}]");
    count_test_nights(test, 2, "\"warn\":[{\"text\":\"2 nights are not complete\"}]");
    CHECK(test, view_month_test_says(count_test_goods(1, 0, 0), "\"about\":[{\"text\":\"by recipe, 1 item has no price, it can become more\"}]"));
    CHECK(test, view_month_test_says(count_test_goods(2, 0, 0), "\"about\":[{\"text\":\"by recipe, 2 items have no price, it can become more\"}]"));
    CHECK(test, view_month_test_says(count_test_goods(0, 1, 0), "\"about\":[{\"text\":\"by recipe, 1 product has no recipe, it can become more\"}]"));
    CHECK(test, view_month_test_says(count_test_goods(0, 2, 0), "\"about\":[{\"text\":\"by recipe, 2 products have no recipe, it can become more\"}]"));
    CHECK(test, view_month_test_says(count_test_goods(0, 0, 1), "\"warn\":[{\"text\":\"1 night is not counted\"}]"));
    CHECK(test, view_month_test_says(count_test_goods(0, 0, 2), "\"warn\":[{\"text\":\"2 nights are not counted\"}]"));
    count_test_unknown(test, 1, "\"warn\":[{\"text\":\"1 cost is not known\"}]");
    count_test_unknown(test, 2, "\"warn\":[{\"text\":\"2 costs are not known\"}]");
    count_test_more(test, 4, "\"1 more night is not complete.\"");
    count_test_more(test, 5, "\"2 more nights are not complete.\"");
    count_test_to_come(test, 1, "\"1 night to come is not in it yet.\"");
    count_test_to_come(test, 2, "\"2 nights to come are not in it yet.\"");
    count_test_missing(test, 1, "1 cost is missing.");
    count_test_missing(test, 2, "2 costs are missing.");
}

static costs_month *count_test_empty(uint32_t to_come) {
    costs_month *month;
    view_month_test_reset(COUNT_FIRST);
    month = view_month_test_month();
    month->n_to_come = to_come;
    month->row[0] = (costs_night_row){.line = 1, .known = false};
    month->n_rows = 1;
    return month;
}

static void t_a_month_with_nothing_entered_says_so_in_one_sentence(ctest_t *test) {
    (void)count_test_empty(0);
    const char *json = view_month_test_written(COUNT_FIRST);
    CHECK(test, view_month_test_says(json, "\"notes\":[{\"text\":\"Nothing is entered for January yet.\"}]"));
    CHECK(test, view_month_test_says(json, "\"rows\":[]") && view_month_test_says(json, "\"last\":[]"));
    CHECK(test, view_month_test_says(json, "\"lead\":[]") && view_month_test_says(json, "\"wait\":[]"));
    CHECK(test, view_month_test_says(json, "\"short\":[]") && !view_month_test_says(json, "Came in"));
    (void)count_test_empty(1);
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), "\"1 night is still to come.\""));
    (void)count_test_empty(7);
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), "\"7 nights are still to come.\""));
}

static void count_test_is_entered(ctest_t *test) {
    const char *json = view_month_test_written(COUNT_FIRST);
    CHECK(test, view_month_test_says(json, "Came in, ") && !view_month_test_says(json, "Nothing is entered"));
}

static void t_whatever_is_entered_ends_the_sentence(ctest_t *test) {
    count_test_empty(0)->n_nights = 1;
    count_test_is_entered(test);
    count_test_empty(0)->n_with_income = 1;
    count_test_is_entered(test);
    count_test_empty(0)->gross_cents = 1;
    count_test_is_entered(test);
    count_test_empty(0)->tip_cents = 1;
    count_test_is_entered(test);
    count_test_empty(0)->row[0].known = true;
    count_test_is_entered(test);
    count_test_empty(0)->ahead_cents = 1;
    count_test_is_entered(test);
    count_test_empty(0)->ahead_below_cents = 1;
    count_test_is_entered(test);
    costs_month *month = count_test_empty(0);
    month->below[0] = (costs_month_below){.line = 1, .known = true};
    month->n_below = 1;
    count_test_is_entered(test);
    count_test_empty(0)->gaps = COSTS_MONTH_GAP_LIMIT;
    count_test_is_entered(test);
}

static void t_the_amount_with_vat_is_said_only_when_it_differs(ctest_t *test) {
    costs_month *month = count_test_month();
    CHECK(test, !view_month_test_says(view_month_test_written(COUNT_FIRST), "with VAT"));
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), "\"about\":[],\"warn\":[]"));
    month->gross_cents = 120;
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), "1.20\xC2\xA0\xE2\x82\xAC with VAT"));
}

static void t_a_card_is_there_only_with_something_to_show(ctest_t *test) {
    costs_month *month = count_test_month();
    CHECK(test, view_month_sheet_has(month, 0));
    CHECK(test, !view_month_sheet_has(month, VIEW_MONTH_CARD_COSTS) && !view_month_sheet_has(month, VIEW_MONTH_CARD_APART));
    month->tip_cents = 1;
    CHECK(test, view_month_sheet_has(month, VIEW_MONTH_CARD_APART));
    month->tip_cents = 0;
    month->n_below = 1;
    month->n_rows = 1;
    CHECK(test, view_month_sheet_has(month, VIEW_MONTH_CARD_COSTS) && view_month_sheet_has(month, VIEW_MONTH_CARD_APART));
    month->has_lines = false;
    CHECK(test, !view_month_sheet_has(month, VIEW_MONTH_CARD_COSTS) && !view_month_sheet_has(month, VIEW_MONTH_CARD_APART));
}

CTEST_SUITE("view_month_sheet_count", {"one_and_two_of_each_count", t_one_and_two_of_each_count},
            {"what_is_entered_for_later_days_is_said_apart", t_what_is_entered_for_later_days_is_said_apart},
            {"a_month_with_nothing_entered_says_so", t_a_month_with_nothing_entered_says_so_in_one_sentence},
            {"whatever_is_entered_ends_the_sentence", t_whatever_is_entered_ends_the_sentence},
            {"the_amount_with_vat_only_when_it_differs", t_the_amount_with_vat_is_said_only_when_it_differs},
            {"a_card_is_there_only_with_something", t_a_card_is_there_only_with_something_to_show})
