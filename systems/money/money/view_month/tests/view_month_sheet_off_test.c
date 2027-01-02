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
    month->estimated = true;
    month->has_lines = false;
    month->left_known = false;
    return month;
}

static void off_test_said(ctest_t *test, const char *expected) {
    CHECK(test, view_month_test_says(view_month_test_written(OFF_FIRST), expected));
}

static void t_nothing_of_the_costs_without_lines(ctest_t *test) {
    static const char *const forbidden[] = {"Rent", "Kitchen", "777700", "888800", "111100", "999900", "\"part\""};
    (void)off_test_full_month();
    const char *json = view_month_test_written(OFF_FIRST);
    for (uint32_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) CHECK(test, !view_month_test_says(json, forbidden[index]));
    CHECK(test, view_month_test_says(json, "\"reckoned\":false,\"known\":false,\"whole\":false,\"income_whole\":true,\"estimated\":false,"));
    CHECK(test, view_month_test_says(json, "\"gross_cents\":600000,\"net_cents\":500000,\"tips_cents\":1200,"));
    CHECK(test, view_month_test_says(json, "\"nights_cents\":null,\"month_cents\":null,\"goods_cents\":null,"));
    CHECK(test, view_month_test_says(json, "\"costs\":\"away\","));
}

static void t_a_month_not_begun_has_no_income(ctest_t *test) {
    costs_month *month = off_test_full_month();
    month->begun = false;
    off_test_said(test, "\"begun\":false,\"so_far\":false,\"empty\":false,");
    off_test_said(test, "\"gross_cents\":null,\"net_cents\":null,");
    CHECK(test, !view_month_test_says(view_month_test_written(OFF_FIRST), "\"side\":\"after\""));
    month->has_lines = true;
    off_test_said(test, "\"month_cents\":777700,");
    off_test_said(test, "\"nights_cents\":null");
}

static void t_sums_beyond_counting_are_not_known(ctest_t *test) {
    costs_month *month = off_test_full_month();
    month->has_lines = true;
    month->sums_known = false;
    month->gaps = COSTS_MONTH_GAP_OVERFLOW;
    off_test_said(test, "\"beyond\":true,");
    off_test_said(test, "\"gross_cents\":null,\"net_cents\":null,\"tips_cents\":null,\"nights_cents\":null,\"month_cents\":null,");
    off_test_said(test, "\"cost_cents\":null,");
    month->gaps = COSTS_MONTH_GAP_LIMIT;
    off_test_said(test, "\"beyond\":true,");
}

static void t_an_amount_beyond_exact_numbers_is_not_known(ctest_t *test) {
    costs_month *month = off_test_full_month();
    month->gross_cents = 9007199254740991;
    month->net_cents = -9007199254740991;
    off_test_said(test, "\"gross_cents\":9007199254740991,\"net_cents\":-9007199254740991,");
    month->gross_cents = 9007199254740992;
    month->net_cents = INT64_MIN;
    CHECK(test, view_month_test_says(view_month_test_written(OFF_FIRST), "\"gross_cents\":null,\"net_cents\":null,"));
}

static void t_an_income_without_its_vat(ctest_t *test) {
    costs_month *month = off_test_full_month();
    month->has_lines = true;
    month->net_known = false;
    month->night[0].income_state = COSTS_NIGHT_SALES_NO_VAT;
    off_test_said(test, "\"gross_cents\":600000,\"tips_cents\":1200,");
    off_test_said(test, "\"gross_cents\":600000,\"final\":true,\"cost_cents\":111100,\"costs\":\"part\",\"only_till\":false,"
                        "\"event\":null,\"second_event\":null,\"net_cents\":null}");
}

static void t_a_till_still_to_read_names_the_newest_night(ctest_t *test) {
    costs_month *month = off_test_full_month();
    month->night[1] = month->night[0];
    month->night[0].final = false;
    month->night[1].final = false;
    month->night[1].day = OFF_JAN14 - 1;
    month->n_nights = 2;
    month->n_not_final = 2;
    off_test_said(test, "\"so_far\":true,");
    off_test_said(test, "\"open_count\":2,\"open_day\":\"2027-01-14\"");
}

static void t_an_unknown_row_says_why(ctest_t *test) {
    static const uint8_t why[4] = {COSTS_WHY_NO_RATE, COSTS_WHY_TWO_RATES, COSTS_WHY_NOT_KNOWN, COSTS_NIGHT_WHY_LIMIT};
    static const char *const said[4] = {"\"source\":\"no_rate\",", "\"source\":\"two_rates\",", "\"source\":\"no_entry\",", "\"source\":\"part\","};
    for (uint32_t index = 0; index < 4; index++) {
        costs_month *month = off_test_full_month();
        month->has_lines = true;
        month->row[0].known = false;
        month->row[0].why = why[index];
        month->below[0].known = false;
        off_test_said(test, said[index]);
        off_test_said(test, "\"cents\":null}");
        off_test_said(test, "{\"name\":\"Kitchen\",\"estimated\":false,\"cents\":null}");
        off_test_said(test, "\"unknown_count\":1,");
    }
}

static void t_a_long_name_is_cut_at_a_word(ctest_t *test) {
    (void)off_test_full_month();
    view_month_test_event(1, OFF_JAN14, "Бавна музика и дълги писма: вечер за всички които стоят");
    off_test_said(test, "\"event\":\"Бавна музика и дълги писма:\xE2\x80\xA6\"");
}

static void t_a_long_word_is_never_cut_inside_a_letter(ctest_t *test) {
    (void)off_test_full_month();
    view_month_test_event(1, OFF_JAN14, "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
    off_test_said(test, "\"event\":\"ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ\xE2\x80\xA6\"");
}

CTEST_SUITE("view_month_sheet_off", {"nothing_of_the_costs_without_lines", t_nothing_of_the_costs_without_lines},
            {"a_month_not_begun_has_no_income", t_a_month_not_begun_has_no_income},
            {"sums_beyond_counting_are_not_known", t_sums_beyond_counting_are_not_known},
            {"an_amount_beyond_exact_numbers_is_not_known", t_an_amount_beyond_exact_numbers_is_not_known},
            {"an_income_without_its_vat", t_an_income_without_its_vat},
            {"a_till_still_to_read_names_the_newest_night", t_a_till_still_to_read_names_the_newest_night},
            {"an_unknown_row_says_why", t_an_unknown_row_says_why},
            {"a_long_name_is_cut_at_a_word", t_a_long_name_is_cut_at_a_word},
            {"a_long_word_is_never_cut_inside_a_letter", t_a_long_word_is_never_cut_inside_a_letter})
