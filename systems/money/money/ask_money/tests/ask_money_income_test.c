#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { INCOME = MONEY_TOOL_SET_NIGHT_INCOME };

static bool income_is(const char *arguments, const money_sales_night_income *wanted) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    money_sales_night_income income = *wanted;
    income.call = ask_money_bench_call(INCOME, (uint32_t)strlen(arguments));
    if (ask_money_bench_ask(INCOME, arguments) != EVTEST_OK || ask_money_bench_outputs() != 1) return false;
    if (ask_money_bench_output_kind(0) != MONEY_SALES_PUT_NIGHT_INCOME) return false;
    if (!ask_money_bench_output_payload(0, &payload, &bytes) || bytes != sizeof income) return false;
    return memcmp(payload, &income, sizeof income) == 0;
}

static money_sales_night_income income_of(const char *date, int64_t bar_cents, int64_t door_cents, uint32_t visitors) {
    money_sales_night_income income;
    memset(&income, 0, sizeof income);
    income.night = ask_money_bench_night(date);
    income.bar_cents = bar_cents;
    income.door_cents = door_cents;
    income.visitors = visitors;
    return income;
}

static void refused(ctest_t *test, const char *arguments, const char *text) {
    CHECK(test, ask_money_bench_refused(INCOME, arguments, text));
}

static void t_the_figures_of_a_night_become_one_request(ctest_t *test) {
    money_sales_night_income income = income_of("2026-03-14", 70000, 28050, 120);
    CHECK(test, ask_money_bench_reset());
    CHECK(test, income_is("{\"date\":\"2026-03-14\",\"bar\":700,\"door\":280.5,\"visitors\":120}", &income));
    income = income_of("2000-01-01", 0, 7, 0);
    CHECK(test, income_is("{\"door\":0.07,\"bar\":0,\"date\":\"2000-01-01\"}", &income));
    income = income_of("2099-12-31", 100000000, 100000000, 100000);
    CHECK(test, income_is("{\"date\":\"2099-12-31\",\"bar\":1000000,\"door\":1000000.00,\"visitors\":100000}", &income));
    income = income_of("2026-03-14", 1, 1, 1);
    CHECK(test, income_is("{\"date\":\"2026-03-14\",\"bar\":0.01,\"door\":0.01,\"visitors\":1}", &income));
}

static void t_date_bar_and_door_are_required_in_this_order(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    refused(test, "{}", "date: required.");
    refused(test, "{\"door\":1,\"visitors\":0}", "date: required.");
    refused(test, "{\"date\":\"2026-03-14\"}", "bar: required.");
    refused(test, "{\"date\":\"2026-03-14\",\"door\":1}", "bar: required.");
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"visitors\":0}", "door: required.");
}

static void t_bad_values_are_named(ctest_t *test) {
    static const char bar[] = "bar: give euro as a number from 0 to 1000000 with at most two decimals.";
    static const char door[] = "door: give euro as a number from 0 to 1000000 with at most two decimals.";
    static const char date[] = "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
    CHECK(test, ask_money_bench_reset());
    refused(test, "{\"date\":\"14.03.2026\",\"bar\":1,\"door\":1}", date);
    refused(test, "{\"date\":\"1999-12-31\",\"bar\":1,\"door\":1}", date);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":-1,\"door\":1}", bar);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1.005,\"door\":1}", bar);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1000000.01,\"door\":1}", bar);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"door\":\"1\"}", door);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"door\":null}", door);
}

static void t_visitors_are_a_whole_number_of_people(ctest_t *test) {
    static const char visitors[] = "visitors: give a whole number from 1 to 100000.";
    CHECK(test, ask_money_bench_reset());
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"door\":1,\"visitors\":0}", visitors);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"door\":1,\"visitors\":-3}", visitors);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"door\":1,\"visitors\":100001}", visitors);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"door\":1,\"visitors\":1.5}", visitors);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"door\":1,\"visitors\":\"120\"}", visitors);
    refused(test, "{\"date\":\"2026-03-14\",\"bar\":1,\"door\":1,\"visitors\":null}", visitors);
}

static void t_an_unknown_argument_is_named_first(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    refused(test, "{\"guests\":120,\"date\":\"bad\"}", "unknown argument: guests.");
    refused(test, "{\"expected\":1}", "unknown argument: expected.");
}

static void t_arguments_that_do_not_parse_are_broken(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    CHECK(test, bench_broken(INCOME, "{"));
    CHECK(test, bench_broken(INCOME, "{\"bar\":1,\"bar\":2}"));
}

CTEST_SUITE("ask_money_income",
            {"the_figures_of_a_night_become_one_request", t_the_figures_of_a_night_become_one_request},
            {"date_bar_and_door_are_required_in_this_order", t_date_bar_and_door_are_required_in_this_order},
            {"bad_values_are_named", t_bad_values_are_named},
            {"visitors_are_a_whole_number_of_people", t_visitors_are_a_whole_number_of_people},
            {"an_unknown_argument_is_named_first", t_an_unknown_argument_is_named_first},
            {"arguments_that_do_not_parse_are_broken", t_arguments_that_do_not_parse_are_broken})
