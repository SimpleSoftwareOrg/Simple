#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { COUNT_FIRST = 20819 };

static costs_month *count_test_month(void) {
    view_month_test_reset(COUNT_FIRST);
    costs_month *month = view_month_test_month();
    month->gross_cents = 100;
    month->net_cents = 100;
    return month;
}

static void count_test_said(ctest_t *test, const char *expected) {
    CHECK(test, view_month_test_says(view_month_test_written(COUNT_FIRST), expected));
}

static void t_each_count_stands_under_its_name(ctest_t *test) {
    costs_month *month = count_test_month();
    month->n_with_income = 2;
    month->n_incomplete = 3;
    month->n_to_come = 4;
    month->goods.items_without_price = 5;
    month->goods.products_without_recipe = 6;
    month->goods.nights_without = 7;
    month->n_rows = 2;
    month->row[0] = (costs_night_row){.line = 1, .known = false};
    month->row[1] = (costs_night_row){.line = 1, .known = false, .below = true};
    count_test_said(test, "\"income_nights_count\":2,\"to_come_count\":4,\"open_count\":0,\"incomplete_count\":3,\"unknown_count\":1,");
    count_test_said(test, "\"no_price_count\":5,\"no_recipe_count\":6,\"uncounted_count\":7,\"further_count\":3,");
}

static void t_nights_without_tips_are_counted_and_no_sum_is_made_up(ctest_t *test) {
    costs_month *month = count_test_month();
    count_test_said(test, "\"tips_cents\":0,");
    count_test_said(test, "\"tips_unknown_count\":0,");
    month->n_tips_known = 1;
    month->n_tips_unknown = 2;
    month->tip_cents = 500;
    count_test_said(test, "\"tips_cents\":500,");
    count_test_said(test, "\"tips_unknown_count\":2,");
    month->n_tips_known = 0;
    month->n_with_income = 3;
    month->tip_cents = 0;
    count_test_said(test, "\"tips_cents\":null");
    CHECK(test, view_month_sheet_has(month, VIEW_MONTH_CARD_APART));
}

static void t_the_newest_three_stand_alone_and_the_others_are_counted(ctest_t *test) {
    costs_month *month = count_test_month();
    month->n_nights = 5;
    for (uint32_t index = 0; index < 5; index++) {
        month->night[index] = (costs_month_night){.final = true, .day = COUNT_FIRST + (int32_t)index, .missing = index, .took_place = true};
    }
    month->night[0].reasons = COSTS_NIGHT_LEFT_NO_SALES;
    count_test_said(test, "\"further_count\":2,");
    count_test_said(test, "\"unfinished\":[{\"night_day\":\"2027-01-03\",\"why\":\"costs\",\"missing_count\":2},"
                          "{\"night_day\":\"2027-01-04\",\"why\":\"costs\",\"missing_count\":3},"
                          "{\"night_day\":\"2027-01-05\",\"why\":\"costs\",\"missing_count\":4}]");
}

static void t_why_a_night_is_not_finished(ctest_t *test) {
    costs_month *month = count_test_month();
    month->n_nights = 3;
    for (uint32_t index = 0; index < 3; index++) {
        month->night[index] = (costs_month_night){.final = true, .day = COUNT_FIRST + (int32_t)index, .took_place = true};
    }
    month->night[0].reasons = COSTS_NIGHT_LEFT_NO_SALES;
    month->night[1].reasons = COSTS_NIGHT_LEFT_NO_VAT;
    count_test_said(test, "\"why\":\"income\",\"missing_count\":0}");
    count_test_said(test, "\"why\":\"vat\",\"missing_count\":0}");
    count_test_said(test, "\"why\":\"limit\",\"missing_count\":0}");
}

static void t_what_is_entered_for_later_days_stands_apart(ctest_t *test) {
    costs_month *month = count_test_month();
    count_test_said(test, "\"later_cents\":0,\"later_below_cents\":0,");
    month->ahead_cents = 30000;
    month->ahead_below_cents = 90000;
    count_test_said(test, "\"later_cents\":30000,\"later_below_cents\":90000,");
    month->has_lines = false;
    count_test_said(test, "\"later_cents\":null,\"later_below_cents\":null");
}

static costs_month *count_test_empty(void) {
    view_month_test_reset(COUNT_FIRST);
    costs_month *month = view_month_test_month();
    month->row[0] = (costs_night_row){.line = 1, .known = false};
    month->n_rows = 1;
    return month;
}

static void t_a_month_with_nothing_entered_is_empty(ctest_t *test) {
    (void)count_test_empty();
    count_test_said(test, "\"empty\":true,\"reckoned\":true,\"known\":false,");
}

static void t_whatever_is_entered_ends_the_empty_month(ctest_t *test) {
    static const char filled[] = "\"empty\":false,\"reckoned\":true,\"known\":true,";
    count_test_empty()->n_nights = 1;
    count_test_said(test, filled);
    count_test_empty()->n_with_income = 1;
    count_test_said(test, filled);
    count_test_empty()->gross_cents = 1;
    count_test_said(test, filled);
    count_test_empty()->tip_cents = 1;
    count_test_said(test, filled);
    count_test_empty()->row[0].known = true;
    count_test_said(test, filled);
    count_test_empty()->ahead_cents = 1;
    count_test_said(test, filled);
    count_test_empty()->ahead_below_cents = 1;
    count_test_said(test, filled);
    costs_month *month = count_test_empty();
    month->below[0] = (costs_month_below){.line = 1, .known = true};
    month->n_below = 1;
    count_test_said(test, filled);
    count_test_empty()->gaps = COSTS_MONTH_GAP_LIMIT;
    count_test_said(test, filled);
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
    month->row[0].below = true;
    CHECK(test, !view_month_sheet_has(month, VIEW_MONTH_CARD_COSTS));
    month->has_lines = false;
    CHECK(test, !view_month_sheet_has(month, VIEW_MONTH_CARD_COSTS) && !view_month_sheet_has(month, VIEW_MONTH_CARD_APART));
}

CTEST_SUITE("view_month_sheet_count", {"each_count_stands_under_its_name", t_each_count_stands_under_its_name},
            {"nights_without_tips_are_counted", t_nights_without_tips_are_counted_and_no_sum_is_made_up},
            {"the_newest_three_stand_alone", t_the_newest_three_stand_alone_and_the_others_are_counted},
            {"why_a_night_is_not_finished", t_why_a_night_is_not_finished},
            {"what_is_entered_for_later_days_stands_apart", t_what_is_entered_for_later_days_stands_apart},
            {"a_month_with_nothing_entered_is_empty", t_a_month_with_nothing_entered_is_empty},
            {"whatever_is_entered_ends_the_empty_month", t_whatever_is_entered_ends_the_empty_month},
            {"a_card_is_there_only_with_something", t_a_card_is_there_only_with_something_to_show})
