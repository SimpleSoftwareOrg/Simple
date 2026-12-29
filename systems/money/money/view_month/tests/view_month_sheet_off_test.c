#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { OFF_FIRST = 20819, OFF_JAN14 = 20832 };

static costs_month *off_test_full_month(void) {
    view_month_test_reset(OFF_FIRST);
    costs_month *month = view_month_test_month();
    (void)view_month_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    (void)view_month_test_line("Kitchen", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    month->row[0] = (costs_night_row){.line = 1, .cents = 777700, .known = true};
    month->n_rows = 1;
    month->below[0] = (costs_month_below){.line = 2, .cents = 888800, .known = true};
    month->n_below = 1;
    month->night[0] = (costs_month_night){.final = true, .gross_cents = 600000, .net_cents = 500000, .cost_cents = 111100, .day = OFF_JAN14,
                                          .income_state = COSTS_NIGHT_SALES_KNOWN, .took_place = true, .missing = 2};
    month->n_nights = 1;
    month->n_incomplete = 1;
    month->n_to_come = 3;
    month->n_with_income = 1;
    month->goods = (costs_month_goods){.net_cents = 999900, .items_without_price = 3, .known = true};
    month->month_cents = 777700;
    month->night_cents = 111100;
    month->gross_cents = 600000;
    month->net_cents = 500000;
    month->tip_cents = 1200;
    month->has_lines = false;
    month->left_known = false;
    return month;
}

static void t_no_word_of_costs_without_lines(ctest_t *test) {
    (void)off_test_full_month();
    const char *json = view_month_test_written(OFF_FIRST);
    static const char *const forbidden[] = {"Costs ", " cost", "missing", "not complete", "Goods", "recipe", "Rent", "Kitchen",
                                            "investment", "7,777", "8,888", "1,111", "9,999", "Stays", " less "};
    for (uint32_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        CHECK(test, !view_month_test_says(json, forbidden[index]));
    }
    CHECK(test, view_month_test_says(json, "Came in, 1 night, without VAT"));
    CHECK(test, view_month_test_says(json, "\"how\":\"for the staff\""));
    CHECK(test, view_month_test_says(json, "3 nights to come are not in it yet."));
    CHECK(test, view_month_test_says(json, "\"amount\":\"5,000.00\xC2\xA0\xE2\x82\xAC\""));
}

static void t_no_vat_says_known_so_far_only_when_something_is_missing(ctest_t *test) {
    costs_month *month = off_test_full_month();
    month->has_lines = true;
    month->night[0].missing = 0;
    month->night[0].income_state = COSTS_NIGHT_SALES_NO_VAT;
    CHECK(test, view_month_test_says(view_month_test_written(OFF_FIRST), "with VAT less 1,111.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, !view_month_test_says(view_month_test_written(OFF_FIRST), "known so far"));
}

static void t_a_till_still_to_read_says_so_far_and_names_the_night(ctest_t *test) {
    costs_month *month = off_test_full_month();
    month->has_lines = true;
    month->open = false;
    month->left_known = true;
    month->left_cents = 100000;
    month->night[0].missing = 0;
    month->night[0].left_known = true;
    month->night[0].final = false;
    month->n_incomplete = 0;
    month->n_not_final = 1;
    const char *json = view_month_test_written(OFF_FIRST);
    CHECK(test, view_month_test_says(json, "\"good\":[]"));
    CHECK(test, view_month_test_says(json, " so far.\"}]"));
    CHECK(test, view_month_test_says(json, "Receipts of Thursday 14 January can still come in."));
    CHECK(test, view_month_test_says(json, " so far\",\"amount\""));
}

static void t_an_unknown_row_says_why(ctest_t *test) {
    static const uint8_t why[3] = {COSTS_WHY_NO_RATE, COSTS_WHY_TWO_RATES, COSTS_WHY_NOT_KNOWN};
    static const char *const said[3] = {"there is no rate for this month", "two rates say something else", "not known yet"};
    for (uint32_t index = 0; index < 3; index++) {
        costs_month *month = off_test_full_month();
        month->has_lines = true;
        month->row[0].known = false;
        month->row[0].why = why[index];
        CHECK(test, view_month_test_says(view_month_test_written(OFF_FIRST), said[index]));
    }
}

static void t_a_month_cost_without_an_amount_is_said(ctest_t *test) {
    costs_month *month = off_test_full_month();
    month->has_lines = true;
    month->left_known = true;
    month->row[0] = (costs_night_row){.line = 1, .known = false, .why = COSTS_WHY_NOT_KNOWN};
    month->below[0].known = false;
    const char *json = view_month_test_written(OFF_FIRST);
    CHECK(test, view_month_test_says(json, "\"missing\":[{\"name\":\"Rent\",\"how\":\"no amount entered\",\"amount\":\"not known yet\"}]"));
    CHECK(test, view_month_test_says(json, "\"text\":\"Rent is not known yet.\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"Stays, known so far\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"Known so far\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"Kitchen\",\"how\":\"an investment\",\"amount\":\"not known yet\""));
    CHECK(test, !view_month_test_says(json, "Kitchen is not known"));
}

static void t_a_long_name_is_cut_at_a_word(ctest_t *test) {
    (void)off_test_full_month();
    view_month_test_event(1, OFF_JAN14, "Бавна музика и дълги писма: вечер за всички които стоят");
    CHECK(test, view_month_test_says(view_month_test_written(OFF_FIRST), "\"event\":\"Бавна музика и дълги писма:\xE2\x80\xA6\""));
}

static void t_a_long_word_is_never_cut_inside_a_letter(ctest_t *test) {
    (void)off_test_full_month();
    view_month_test_event(1, OFF_JAN14, "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
    CHECK(test, view_month_test_says(view_month_test_written(OFF_FIRST), "\"event\":\"ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ\xE2\x80\xA6\""));
}

CTEST_SUITE("view_month_sheet_off", {"a_till_still_to_read_says_so_far_and_names_the_night", t_a_till_still_to_read_says_so_far_and_names_the_night},
            {"no_word_of_costs_without_lines", t_no_word_of_costs_without_lines},
           {"known_so_far_needs_something_missing", t_no_vat_says_known_so_far_only_when_something_is_missing},
           {"an_unknown_row_says_why", t_an_unknown_row_says_why},
           {"a_month_cost_without_an_amount_is_said", t_a_month_cost_without_an_amount_is_said},
           {"a_long_name_is_cut_at_a_word", t_a_long_name_is_cut_at_a_word},
           {"a_long_word_is_never_cut_inside_a_letter", t_a_long_word_is_never_cut_inside_a_letter})
