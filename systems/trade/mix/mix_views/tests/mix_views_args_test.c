#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_views/tests/mix_views_fixture.h"

typedef struct refusal {
    uint16_t tool;
    const char *args;
    const char *text;
} refusal;

static const refusal refusals[] = {
    {MIX_TOOL_RECEIPTS, "{}", "Failed: date: required."},
    {MIX_TOOL_RECEIPTS, "{\"date\":\"9 Jan\"}", "Failed: date: give a night as YYYY-MM-DD."},
    {MIX_TOOL_CATEGORIES, "{\"from_date\":\"2026-01-09\",\"to_date\":\"soon\"}", "Failed: to_date: give a night as YYYY-MM-DD."},
    {MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"register\":\"kitchen\"}", "Failed: register: give door, bar or other."},
    {MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"hour\":24}", "Failed: hour: give a whole number from 0 to 23."},
    {MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"offset\":16385}", "Failed: offset: give a whole number from 0 to 16384."},
    {MIX_TOOL_RECEIPTS, "{\"date\":\"2026-01-09\",\"till\":2}", "Failed: unknown argument: till."},
    {MIX_TOOL_PRODUCTS, "{}", "Failed: give date, or from_date and to_date."},
    {MIX_TOOL_PRODUCTS, "{\"from_date\":\"2026-01-09\"}", "Failed: give date, or from_date and to_date."},
    {MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\",\"to_date\":\"2026-01-10\"}", "Failed: give date, or from_date and to_date, not both."},
    {MIX_TOOL_PRODUCTS, "{\"from_date\":\"2026-01-10\",\"to_date\":\"2026-01-09\"}", "Failed: from_date: must not be after to_date."},
    {MIX_TOOL_PRODUCTS, "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-04\"}", "Failed: from_date and to_date: at most 62 nights."},
    {MIX_TOOL_PRODUCTS, "{\"date\":\"2026-01-09\",\"category\":\"Wine\"}",
     "Failed: category: no category has that name; list_sales_categories shows them."},
    {MIX_TOOL_CATEGORIES, "{\"date\":\"2026-01-09\",\"category\":\"Beer\"}", "Failed: unknown argument: category."},
    {MIX_TOOL_HOURS, "{\"from_date\":\"2026-01-09\"}", "Failed: unknown argument: from_date."},
    {MIX_TOOL_HOURS, "[1]", ""},
};

static void t_each_bad_argument_is_refused_with_its_reason(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof refusals / sizeof refusals[0]; index++) {
        views_answer answer = views_ask(stock_night(), refusals[index].tool, refusals[index].args);
        CHECK(test, answer.replied);
        CHECK(test, answer.is_error);
        if (refusals[index].text[0] != 0) CHECK_EQ_STR(test, answer.text, refusals[index].text);
        else CHECK(test, strstr(answer.text, "Failed: ") == answer.text);
    }
}

static void t_sixty_two_nights_are_allowed(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_CATEGORIES, "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-03\"}");
    CHECK(test, !answer.is_error);
    CHECK(test, strstr(answer.text, "Sales per category, nights 2026-01-01 to 2026-03-03: total 41.00 EUR\n") == answer.text);
}

static void t_the_old_range_names_are_still_read(ctest_t *test) {
    views_answer answer = views_ask(stock_night(), MIX_TOOL_CATEGORIES, "{\"from\":\"2026-01-01\",\"to\":\"2026-03-03\"}");
    CHECK(test, !answer.is_error);
    CHECK(test, strstr(answer.text, "Sales per category, nights 2026-01-01 to 2026-03-03: ") == answer.text);
    answer = views_ask(stock_night(), MIX_TOOL_PRODUCTS, "{\"from_date\":\"2026-01-09\",\"from\":\"2026-01-09\"}");
    CHECK_EQ_STR(test, answer.text, "Failed: give from_date or from, not both");
    answer = views_ask(stock_night(), MIX_TOOL_PRODUCTS, "{\"to_date\":\"2026-01-09\",\"to\":\"2026-01-09\"}");
    CHECK_EQ_STR(test, answer.text, "Failed: give to_date or to, not both");
}

static void t_a_worker_is_refused(ctest_t *test) {
    static const char night[] = "{\"date\":\"2026-01-09\"}";
    CHECK_EQ_U64(test, views_ask(stock_night(), MIX_TOOL_RECEIPTS, night).outputs, 1);
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK_EQ_U64(test, views_ask_as(stock_night(), caller, MIX_TOOL_RECEIPTS, night).outputs, 0);
    }
}

CTEST_SUITE("mix_views_args",
            {"each_bad_argument_is_refused_with_its_reason", t_each_bad_argument_is_refused_with_its_reason},
            {"sixty_two_nights_are_allowed", t_sixty_two_nights_are_allowed},
            {"the_old_range_names_are_still_read", t_the_old_range_names_are_still_read},
            {"a_worker_is_refused", t_a_worker_is_refused})
