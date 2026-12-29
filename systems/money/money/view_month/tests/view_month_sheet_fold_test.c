#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { FOLD_FIRST = 20788, FOLD_NIGHTS = 31, FOLD_LINES = 48, FOLD_APART = 42 };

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
    CHECK(test, view_month_test_says(json, "\"day\":\"20 earlier nights\",\"event\":\"20,000.00"));
    CHECK(test, view_month_test_says(json, "\"about\":[{\"text\":") && !view_month_test_says(json, "{\"text\":\"\"}"));
    CHECK(test, strstr(strstr(json, "20 earlier nights"), "\"about\":[]") != NULL);
    CHECK(test, view_month_test_says(json, "\"event\":\"20,000.00\xC2\xA0\xE2\x82\xAC less 8,000.00\xC2\xA0\xE2\x82\xAC known so far\""));
    CHECK(test, view_month_test_says(json, "\"to\":\"page_nights:all\""));
    CHECK(test, view_month_test_says(json, "\"under\":[{\"text\":\"2 of them are not complete\"}]"));
}

static void t_the_largest_costs_stay_and_the_rest_adds_up(ctest_t *test) {
    const char *json = fold_test_worst();
    CHECK(test, view_month_test_says(json, "\"name\":\"31 more costs\",\"how\":\"the smaller ones\""));
    CHECK(test, view_month_test_says(json, "\"amount\":\"35,960.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"amount\":\"1,410.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, !view_month_test_says(json, "\"amount\":\"1,310.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, view_month_test_says(json, "\"how\":\"no amount entered\",\"amount\":\"not known yet\""));
    CHECK(test, view_month_test_says(json, "\"name\":\"3 more investments\""));
}

CTEST_SUITE("view_month_sheet_fold", {"the_earlier_nights_stand_in_one_row_that_adds_up", t_the_earlier_nights_stand_in_one_row_that_adds_up},
            {"the_largest_costs_stay_and_the_rest_adds_up", t_the_largest_costs_stay_and_the_rest_adds_up})
