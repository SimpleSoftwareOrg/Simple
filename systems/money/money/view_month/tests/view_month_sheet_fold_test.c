#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { FOLD_FIRST = 20788, FOLD_NIGHTS = 31, FOLD_LINES = 48, FOLD_APART = 42, FOLD_SINGLE = 12 };

static void fold_test_night(costs_month *month, uint32_t index) {
    bool open = index == 20u || index == 30u;
    month->night[index] = (costs_month_night){.final = true, .gross_cents = 120000, .net_cents = 100000, .cost_cents = 40000, .left_cents = 60000,
                                              .day = FOLD_FIRST + (int32_t)(30u - index), .income_state = COSTS_NIGHT_SALES_KNOWN,
                                              .took_place = true, .left_known = !open, .missing = open ? 1u : 0u};
    month->n_nights++;
    month->n_incomplete += open ? 1u : 0u;
}

static void fold_test_line(costs_month *month, uint32_t index) {
    int64_t cents = 100000 + (int64_t)index * 1000;
    bool apart = index >= FOLD_APART;
    bool known = index != 0 && index != FOLD_APART;
    uint32_t line = view_month_test_line("A cost with a name of the full length here ok", MONEY_COSTS_PER_MONTH,
                                         apart ? MONEY_COSTS_IS_INVESTMENT : MONEY_COSTS_IS_COST);
    if (apart) {
        month->below[month->n_below++] = (costs_month_below){.line = line, .cents = known ? cents : 0, .known = known};
        return;
    }
    month->row[month->n_rows++] = (costs_night_row){.line = line, .cents = known ? cents : 0, .known = known,
                                                    .why = known ? 0 : COSTS_WHY_NOT_KNOWN};
    month->month_cents += known ? cents : 0;
}

static const char *fold_test_worst(void) {
    view_month_test_reset(FOLD_FIRST);
    costs_month *month = view_month_test_month();
    for (uint32_t index = 0; index < FOLD_NIGHTS; index++) fold_test_night(month, index);
    for (uint32_t index = 0; index < FOLD_LINES; index++) fold_test_line(month, index);
    return view_month_test_written(FOLD_FIRST);
}

static void t_the_earlier_nights_stand_in_one_row_that_adds_up(ctest_t *test) {
    const char *json = fold_test_worst();
    CHECK(test, view_month_test_says(json, "\"earlier\":[{\"id\":\"earlier\",\"to_nights\":\"page_nights:all\",\"nights_count\":20,\"income_cents\":2000000,"
                                           "\"cost_cents\":800000,\"with_vat\":false,\"estimated\":false,\"incomplete_count\":2,\"open_count\":0}]"));
}

static void t_twelve_nights_stand_alone(ctest_t *test) {
    view_month_test_reset(FOLD_FIRST);
    costs_month *month = view_month_test_month();
    for (uint32_t index = 0; index < FOLD_SINGLE; index++) fold_test_night(month, index);
    CHECK(test, view_month_test_says(view_month_test_written(FOLD_FIRST), "\"earlier\":[]"));
    fold_test_night(month, FOLD_SINGLE);
    CHECK(test, view_month_test_says(view_month_test_written(FOLD_FIRST), "\"nights_count\":2,\"income_cents\":200000,"));
    month->night[FOLD_SINGLE].income_state = COSTS_NIGHT_SALES_NO_VAT;
    month->night[FOLD_SINGLE].final = false;
    CHECK(test, view_month_test_says(view_month_test_written(FOLD_FIRST), "\"income_cents\":220000,\"cost_cents\":80000,\"with_vat\":true,"));
    CHECK(test, view_month_test_says(view_month_test_written(FOLD_FIRST), "\"open_count\":1}"));
    month->night[FOLD_SINGLE].took_place = false;
    month->night[FOLD_SINGLE].only_till = true;
    CHECK(test, view_month_test_says(view_month_test_written(FOLD_FIRST),
                                     "\"nights_count\":1,\"income_cents\":220000,\"cost_cents\":80000,"));
    month->has_lines = false;
    CHECK(test, view_month_test_says(view_month_test_written(FOLD_FIRST), "\"income_cents\":220000,\"with_vat\":true,\"estimated\":false,"
                                                                          "\"incomplete_count\":0,"));
}

static void t_the_largest_costs_stay_and_the_rest_adds_up(ctest_t *test) {
    const char *json = fold_test_worst();
    CHECK(test, view_month_test_says(json, "\"lines\":[{\"name\":\"A cost with a name of the full length here ok\",\"result\":\"cost\","
                                           "\"estimated\":false,\"source\":\"no_entry\",\"cents\":null}"));
    CHECK(test, view_month_test_says(json, "\"cents\":141000}") && !view_month_test_says(json, "\"cents\":131000}"));
    CHECK(test, view_month_test_says(json, "\"more\":[{\"lines_count\":31,\"unknown_count\":0,\"cents\":3596000}]"));
    CHECK(test, view_month_test_says(json, "\"more_below\":[{\"lines_count\":3,\"unknown_count\":0,\"cents\":"));
}

CTEST_SUITE("view_month_sheet_fold", {"the_earlier_nights_stand_in_one_row_that_adds_up", t_the_earlier_nights_stand_in_one_row_that_adds_up},
            {"twelve_nights_stand_alone", t_twelve_nights_stand_alone},
            {"the_largest_costs_stay_and_the_rest_adds_up", t_the_largest_costs_stay_and_the_rest_adds_up})
