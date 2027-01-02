#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_gaps/tests/view_gaps_sheet_kit.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"

enum { NIGHT_FIRST = 20819, NIGHT_SINCE = 20810 };

static void seed_rate_and_usual(uint32_t line, int32_t since, int64_t cents, uint32_t quarters) {
    costs_book *book = view_gaps_test_book();
    book->rate[book->n_rates].said = (money_costs_rate_set){
        .fact = ++book->last_fact, .line = line, .since_day = since, .vat = 900,
        .paid = MONEY_COSTS_PAID_CASH, .state = MONEY_COSTS_RATE_IS_SET,
        .amount_days = MONEY_COSTS_WEEKDAYS_ALL};
    for (uint32_t day = 0u; day < MONEY_COSTS_WEEKDAYS; day++) {
        book->rate[book->n_rates].said.amounts[day] = cents;
    }
    book->n_rates++;
    if (quarters == 0u) return;
    book->usual[book->n_usual] = (money_costs_usual_set){
        .fact = ++book->last_fact, .line = line, .since_day = since,
        .number = quarters, .days = MONEY_COSTS_WEEKDAYS_ALL,
        .state = MONEY_COSTS_USUAL_IS_SET};
    book->n_usual++;
}

static void t_night_event_names_zero_one_two_three(ctest_t *test) {
    uint32_t line;
    costs_gaps *gaps;
    const char *json;
    view_gaps_test_reset(NIGHT_FIRST);
    line = view_gaps_test_line("Bar", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    view_gaps_test_event(1u, NIGHT_FIRST + 1, "Alpha");
    view_gaps_test_event(2u, NIGHT_FIRST + 1, "Beta");
    view_gaps_test_event(3u, NIGHT_FIRST + 2, "Gamma");
    view_gaps_test_event(4u, NIGHT_FIRST + 2, "Delta");
    view_gaps_test_event(5u, NIGHT_FIRST + 2, "Epsilon");
    view_gaps_test_event(6u, NIGHT_FIRST + 3, "Solo");
    gaps = view_gaps_test_gaps();
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_NIGHT, .line = {line}, .n_lines = 1, .nights = 1u, .key = "night-01"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_NIGHT, .line = {line}, .n_lines = 1, .nights = 1u << 1, .key = "night-02"};
    gaps->gap[2] = (costs_gap){.kind = COSTS_GAP_NIGHT, .line = {line}, .n_lines = 1, .nights = 1u << 2, .key = "night-03"};
    gaps->gap[3] = (costs_gap){.kind = COSTS_GAP_NIGHT, .line = {line}, .n_lines = 1, .nights = 1u << 3, .key = "night-04"};
    gaps->count = 4u;
    json = view_gaps_test_written(NIGHT_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"id\":\"night-01\",\"kind\":\"night\",\"nights_count\":1,\"first_day\":\"2027-01-01\""));
    CHECK(test, view_gaps_test_says(json, "\"id\":\"night-01\"") && view_gaps_test_says(json, "\"name\":null"));
    CHECK(test, view_gaps_test_says(json, "\"name\":\"Alpha, Beta\""));
    CHECK(test, view_gaps_test_says(json, "\"name\":\"Gamma and 2 more\""));
    CHECK(test, view_gaps_test_says(json, "\"name\":\"Solo\""));
}

static void seed_income_night(void) {
    uint32_t bar;
    uint32_t clean;
    uint32_t flat;
    uint32_t bill;
    costs_month *month;
    costs_gaps *gaps;
    view_gaps_test_reset(NIGHT_FIRST);
    bar = view_gaps_test_line("Bar", MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    clean = view_gaps_test_line("Clean", MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    flat = view_gaps_test_line("DJ", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    bill = view_gaps_test_line("Power", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    seed_rate_and_usual(bar, NIGHT_SINCE, 5000, 8u);
    seed_rate_and_usual(clean, NIGHT_SINCE, 1000, 10u);
    seed_rate_and_usual(flat, NIGHT_SINCE, 15000, 4u);
    month = view_gaps_test_month();
    month->night[0] = (costs_month_night){.day = NIGHT_FIRST + 1, .took_place = true,
                                          .income_state = COSTS_NIGHT_SALES_KNOWN, .gross_cents = 240000};
    month->n_nights = 1u;
    view_gaps_test_event(1u, NIGHT_FIRST + 1, "Show");
    gaps = view_gaps_test_gaps();
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_NIGHT, .line = {bar, clean, flat}, .n_lines = 3,
                               .nights = 1u << 1, .entries = 3u, .key = "night-02"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_BILL, .line = {bill}, .n_lines = 1, .key = "bill-4"};
    gaps->count = 2u;
}

static void t_night_income_starts_hints_and_sum_date(ctest_t *test) {
    const char *json;
    const char *sum;
    seed_income_night();
    json = view_gaps_test_written(NIGHT_FIRST, VIEW_GAPS_PART_QUESTIONS);
    CHECK(test, view_gaps_test_says(json, "\"income_cents\":240000"));
    CHECK(test, view_gaps_test_says(json, "\"label\":\"Bar\",\"unit\":\"people\",\"asks_vat\":false,\"number\":2,\"hint\":\"as on "));
    CHECK(test, view_gaps_test_says(json, "\"label\":\"Clean\",\"unit\":\"hours\",\"asks_vat\":false,\"hint\":\"2.5 hours, as on "));
    CHECK(test, view_gaps_test_says(json, "\"label\":\"DJ\",\"unit\":\"money\",\"asks_vat\":false,\"amount\":15000,\"hint\":\"as on "));
    sum = view_gaps_test_written(NIGHT_FIRST, VIEW_GAPS_PART_SUM);
    CHECK(test, view_gaps_test_says(sum, "{\"name\":\"Show\",\"nights_count\":1,\"first_day\":\"2027-01-02\"}"));
    CHECK(test, view_gaps_test_says(sum, "{\"name\":\"Power\",\"nights_count\":0,\"first_day\":null}"));
}

static void t_night_two_per_event_lines_and_later_paging(ctest_t *test) {
    uint32_t first_ev;
    uint32_t second_ev;
    costs_gaps *gaps;
    const char *first_page;
    const char *second_page;
    const char *round_page;
    view_gaps_test_reset(NIGHT_FIRST);
    first_ev = view_gaps_test_line("Ushers", MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    second_ev = view_gaps_test_line("Lights", MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    view_gaps_test_event(1u, NIGHT_FIRST + 1, "Early");
    view_gaps_test_event(2u, NIGHT_FIRST + 1, "Late");
    view_gaps_test_event(3u, NIGHT_FIRST + 4, "Next");
    gaps = view_gaps_test_gaps();
    gaps->gap[0] = (costs_gap){.kind = COSTS_GAP_NIGHT, .line = {first_ev, second_ev}, .n_lines = 2,
                               .nights = 1u << 1, .entries = 4u, .key = "night-02"};
    gaps->gap[1] = (costs_gap){.kind = COSTS_GAP_NIGHT, .line = {first_ev}, .n_lines = 1,
                               .nights = 1u << 4, .entries = 1u, .key = "night-05"};
    gaps->count = 2u;
    first_page = view_gaps_test_written_page(NIGHT_FIRST, core_str_from_cstr(""), 1u);
    CHECK(test, view_gaps_test_says(first_page, "\"id\":\"night-02\"") && view_gaps_test_says(first_page, "\"label\":\"Ushers\"") &&
                view_gaps_test_says(first_page, "\"label\":\"Lights\""));
    second_page = view_gaps_test_written_page(NIGHT_FIRST, core_str_from_cstr("night-02"), 1u);
    CHECK(test, view_gaps_test_says(second_page, "\"id\":\"night-05\"") && view_gaps_test_says(second_page, "\"to_gaps\":\"money_gaps:2027-01\""));
    round_page = view_gaps_test_written_page(NIGHT_FIRST, core_str_from_cstr("night-05"), 1u);
    CHECK(test, view_gaps_test_says(round_page, "\"id\":\"night-02\""));
    CHECK_EQ_U64(test, view_gaps_test_rest(NIGHT_FIRST, core_str_from_cstr(""), 1u), 1u);
}

CTEST_SUITE("view_gaps_sheet_night",
            {"night_event_names_zero_one_two_three", t_night_event_names_zero_one_two_three},
            {"night_income_starts_hints_and_sum_date", t_night_income_starts_hints_and_sum_date},
            {"night_two_per_event_lines_and_later_paging", t_night_two_per_event_lines_and_later_paging})
