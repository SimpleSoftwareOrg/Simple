#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"
#include "systems/money/money/ask_money/tests/ask_money_gap_kit.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"

enum {
    ADD = MONEY_TOOL_ADD_COST_LINE,
    POS = MONEY_TOOL_SET_COST_POSITION,
    RATE = MONEY_TOOL_SET_COST_RATE,
    CREW = MONEY_TOOL_SET_USUAL_CREW,
    ANS = MONEY_TOOL_ANSWER_COST_GAP
};

static const int64_t call_time_us = 1801526400000000;
static const char event_a[] = "11111111-1111-4111-8111-111111111111";
static const char event_b[] = "22222222-2222-4222-8222-222222222222";
static costs_month_scratch night_scratch;
static costs_gaps night_gaps;
static money_sales_shared_sales night_sales;

static const costs_gap *find_night(const char *key) {
    costs_month_input input = {.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(),
                               .sales = &night_sales, .first = ask_money_bench_night("2027-01-01"),
                               .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find_nights(&input, &night_scratch, &night_gaps);
    return costs_gaps_named(&night_gaps, core_str_from_cstr(key));
}

static bool fold_position(uint8_t number, const char *name) {
    staff_position fact = {.position = number, .pay_cents = 4000};
    memcpy(fact.name, name, strlen(name));
    return ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact, true) == EVTEST_OK;
}

static bool setup_base(bool two_events) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(event_a, "2027-01-02", 20, 3) || !ask_money_bench_draft(event_a, "Alpha")) return false;
    if (!two_events) return true;
    return ask_money_bench_event(event_b, "2027-01-02", 23, 3) && ask_money_bench_draft(event_b, "Beta");
}

static bool setup_night_lines(void) {
    return setup_base(true) &&
           gap_kit_done_tool(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\"") &&
           gap_kit_done_tool(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\"") &&
           gap_kit_done_tool(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"") &&
           fold_position(1u, "Bar") &&
           gap_kit_done_tool(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"") &&
           gap_kit_done_tool(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0") &&
           gap_kit_done_tool(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-01\",\"amount\":10,\"vat\":0") &&
           gap_kit_done_tool(RATE, "\"line\":\"Ushers\",\"from\":\"2027-01-01\",\"amount\":40,\"vat\":0");
}

static void t_two_events_per_event_line_and_summary(ctest_t *test) {
    static const char args[] =
        "\"month\":\"2027-01\",\"gap\":\"night-02\","
        "\"answers\":[{\"place\":1,\"number\":2},{\"place\":2,\"number\":3.5},{\"place\":3,\"number\":1}]";
    const costs_gap *gap;
    CHECK(test, setup_night_lines());
    gap = find_night("night-02");
    CHECK(test, gap != NULL && gap->n_lines == 3u && gap->entries == 4u);
    CHECK(test, gap_kit_answers(ANS, args, MONEY_OUTCOME_READ, "Night 2027-01-02 (Alpha, Beta)."));
    CHECK(test, strstr(gap_kit_said(), "Bar on 1 night: 2 people, 100.00 EUR") != NULL);
    CHECK(test, strstr(gap_kit_said(), "Clean on 1 night: 3.5 hours, 35.00 EUR") != NULL);
    CHECK(test, strstr(gap_kit_said(), "Ushers on 2 events: 1 person, 40.00 EUR each, 80.00 EUR together") != NULL);
    CHECK(test, gap_kit_done_seen(ANS, args, gap_kit_read_seen()));
    CHECK_EQ_U64(test, gap_kit_facts(), 4u);
    CHECK(test, find_night("night-02") == NULL);
}

static void t_zero_closes_and_empty_keeps_open_and_none_refused(ctest_t *test) {
    static const char all_zero[] =
        "\"month\":\"2027-01\",\"gap\":\"night-02\","
        "\"answers\":[{\"place\":1,\"number\":0},{\"place\":2,\"number\":0},{\"place\":3,\"number\":0}]";
    static const char one_empty[] =
        "\"month\":\"2027-01\",\"gap\":\"night-02\","
        "\"answers\":[{\"place\":1,\"number\":0},{\"place\":3,\"number\":0}]";
    static const char none_given[] = "\"month\":\"2027-01\",\"gap\":\"night-02\",\"answers\":[]";
    const costs_gap *gap;
    CHECK(test, setup_night_lines());
    CHECK(test, gap_kit_answers(ANS, none_given, MONEY_OUTCOME_REFUSED, "Nothing is entered"));
    CHECK(test, gap_kit_answers(ANS, all_zero, MONEY_OUTCOME_READ, "Bar on 1 night: 0 people, 0.00 EUR"));
    CHECK(test, gap_kit_done_seen(ANS, all_zero, gap_kit_read_seen()));
    CHECK(test, find_night("night-02") == NULL);
    CHECK(test, setup_night_lines());
    CHECK(test, gap_kit_answers(ANS, one_empty, MONEY_OUTCOME_READ, "Stays open: Clean."));
    CHECK(test, gap_kit_done_seen(ANS, one_empty, gap_kit_read_seen()));
    gap = find_night("night-02");
    CHECK(test, gap != NULL && gap->n_lines == 1u && gap->line[0] == 2u);
}

static void t_usual_fills_fitting_and_answered_meanwhile_refused(ctest_t *test) {
    static const char usual_args[] = "\"month\":\"2027-01\",\"gap\":\"night-02\",\"usual\":true";
    const costs_gap *gap;
    CHECK(test, setup_base(true) &&
                gap_kit_done_tool(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\"") &&
                gap_kit_done_tool(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\"") &&
                gap_kit_done_tool(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"") &&
                fold_position(1u, "Bar") &&
                gap_kit_done_tool(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"") &&
                gap_kit_done_tool(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0") &&
                gap_kit_done_tool(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-18\",\"amount\":10,\"vat\":0") &&
                gap_kit_done_tool(RATE, "\"line\":\"Ushers\",\"from\":\"2027-01-01\",\"amount\":40,\"vat\":0"));
    CHECK(test, gap_kit_answers(ANS, usual_args, MONEY_OUTCOME_REFUSED, "no usual suggestion"));
    CHECK(test, gap_kit_done_tool(CREW, "\"from\":\"2027-01-18\",\"lines\":[{\"line\":\"Clean\",\"number\":4}]"));
    CHECK(test, gap_kit_answers(ANS, usual_args, MONEY_OUTCOME_READ, "Clean on 1 night: 4 hours, 40.00 EUR"));
    CHECK(test, strstr(gap_kit_said(), "Stays open: Bar, Ushers.") != NULL);
    CHECK(test, gap_kit_done_seen(ANS, usual_args, gap_kit_read_seen()));
    gap = find_night("night-02");
    CHECK(test, gap != NULL && gap->n_lines == 2u && gap->line[0] == 1u && gap->line[1] == 3u);
    CHECK(test, gap_kit_done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"night-02\","
                                       "\"answers\":[{\"place\":1,\"number\":1},{\"place\":3,\"number\":1}]"));
    CHECK(test, gap_kit_answers(ANS, usual_args, MONEY_OUTCOME_REFUSED, "This is filled in already."));
}

static void t_a_line_filled_meanwhile_does_not_move_the_others(ctest_t *test) {
    static const char first[] = "\"month\":\"2027-01\",\"gap\":\"night-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    static const char stale[] =
        "\"month\":\"2027-01\",\"gap\":\"night-02\",\"answers\":[{\"place\":1,\"number\":3},{\"place\":2,\"number\":4}]";
    static const char second[] = "\"month\":\"2027-01\",\"gap\":\"night-02\",\"answers\":[{\"place\":2,\"number\":4}]";
    CHECK(test, setup_night_lines() && gap_kit_done_tool(ANS, first));
    CHECK(test, gap_kit_answers(ANS, stale, MONEY_OUTCOME_REFUSED, "is not asked any more for this night"));
    CHECK(test, gap_kit_answers(ANS, second, MONEY_OUTCOME_READ, "Clean on 1 night: 4 hours, 40.00 EUR"));
}

static void t_more_than_eight_lines_returns_remainder(ctest_t *test) {
    static const char eight_args[] =
        "\"month\":\"2027-01\",\"gap\":\"night-02\",\"answers\":["
        "{\"place\":1,\"number\":0},{\"place\":2,\"number\":0},{\"place\":3,\"number\":0},"
        "{\"place\":4,\"number\":0},{\"place\":5,\"number\":0},{\"place\":6,\"number\":0},"
        "{\"place\":7,\"number\":0},{\"place\":8,\"number\":0}]";
    const costs_gap *gap;
    CHECK(test, setup_base(false));
    for (uint32_t idx = 0u; idx < 10u; idx++) {
        char cmd[128];
        char rate[128];
        (void)snprintf(cmd, sizeof cmd, "\"name\":\"Line%u\",\"how\":\"per_person_night\"", idx + 1u);
        (void)snprintf(rate, sizeof rate, "\"line\":\"Line%u\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0", idx + 1u);
        CHECK(test, gap_kit_done_tool(ADD, cmd));
        CHECK(test, gap_kit_done_tool(RATE, rate));
    }
    gap = find_night("night-02");
    CHECK(test, gap != NULL && gap->n_lines == 8u);
    CHECK(test, gap_kit_done_tool(ANS, eight_args));
    gap = find_night("night-02");
    CHECK(test, gap != NULL && gap->n_lines == 2u && gap->line[0] == 9u && gap->line[1] == 10u);
}

static void t_mixed_vat_and_unpriced_line_on_night(ctest_t *test) {
    static const char wrong_known_vat[] =
        "\"month\":\"2027-01\",\"gap\":\"night-02\","
        "\"answers\":[{\"place\":1,\"number\":1,\"vat\":9},{\"place\":2,\"amount\":25,\"vat\":9}]";
    static const char good_vat[] =
        "\"month\":\"2027-01\",\"gap\":\"night-02\","
        "\"answers\":[{\"place\":1,\"number\":1},{\"place\":2,\"amount\":25,\"vat\":9}]";
    CHECK(test, setup_base(false));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\""));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Extra\",\"how\":\"per_hour\""));
    CHECK(test, fold_position(1u, "Bar"));
    CHECK(test, fold_position(2u, "Extra"));
    CHECK(test, gap_kit_done_tool(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\""));
    CHECK(test, gap_kit_done_tool(POS, "\"line\":\"Extra\",\"position\":\"Extra\",\"from\":\"2027-01-01\""));
    CHECK(test, gap_kit_done_tool(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20"));
    CHECK(test, gap_kit_answers(ANS, wrong_known_vat, MONEY_OUTCOME_REFUSED, "20.00 %"));
    CHECK(test, gap_kit_done_tool(ANS, good_vat));
    CHECK(test, find_night("night-02") == NULL);
}

static const costs_gap *find_gap(const char *key) {
    costs_month_input input = {.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(),
                               .sales = &night_sales, .first = ask_money_bench_night("2027-01-01"),
                               .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&input, &night_scratch, &night_gaps);
    return costs_gaps_named(&night_gaps, core_str_from_cstr(key));
}

static bool link_series(const char *uuid, uint8_t tag) {
    calendar_put_event_series link = {0};
    link.series_id[0] = tag;
    return bench_identity(uuid, link.event_id) &&
           ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK;
}

static bool fold_series_rate(int32_t since, int64_t cents, uint16_t vat, uint8_t series) {
    money_costs_rate_set rate = {.fact = ask_money_bench_costs()->last_fact + 1u, .line = 1u,
                                 .since_day = since, .amount_days = MONEY_COSTS_WEEKDAYS_ALL,
                                 .vat = vat, .paid = series == 1u ? MONEY_COSTS_PAID_CASH : MONEY_COSTS_PAID_BANK,
                                 .state = MONEY_COSTS_RATE_IS_SET};
    rate.series[0] = series;
    for (uint32_t weekday = 0u; weekday < MONEY_COSTS_WEEKDAYS; weekday++) rate.amounts[weekday] = cents;
    return ask_money_bench_fold(MONEY_COSTS_RATE_SET, &rate, sizeof rate, true) == EVTEST_OK;
}

static bool fold_event_entry(const char *uuid, int32_t day, int64_t cents, uint16_t vat) {
    money_costs_entry_set entry = {.fact = ask_money_bench_costs()->last_fact + 1u, .line = 1u, .day = day,
                                   .amount_cents = cents, .vat = vat, .state = MONEY_COSTS_ENTRY_REAL};
    return bench_identity(uuid, entry.event) &&
           ask_money_bench_fold(MONEY_COSTS_ENTRY_SET, &entry, sizeof entry, true) == EVTEST_OK;
}

static bool setup_two_events_ushers_shift(void) {
    staff_shift_row shift = {.position = 1u, .slot = 1u, .flags = STAFF_ROW_ADDED | STAFF_ROW_PAY_FIXED,
                             .person = 42u, .pay_cents = 5000};
    if (!setup_base(true)) return false;
    if (!gap_kit_done_tool(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"")) return false;
    if (!fold_position(1u, "Ushers")) return false;
    if (!gap_kit_done_tool(POS, "\"line\":\"Ushers\",\"position\":\"Ushers\",\"from\":\"2027-01-01\"")) return false;
    if (!gap_kit_done_tool(RATE, "\"line\":\"Ushers\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0")) return false;
    return bench_identity(event_a, shift.event) &&
           ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &shift, sizeof shift, true) == EVTEST_OK;
}

static void t_per_event_skips_shift_known_event_and_matches_entries(ctest_t *test) {
    static const char ans[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    uint8_t beta_id[MONEY_COSTS_ID_BYTES];
    const costs_gap *crew;
    const costs_gap *night;
    CHECK(test, setup_two_events_ushers_shift() && bench_identity(event_b, beta_id));
    crew = find_gap("crew-02");
    CHECK(test, crew != NULL && crew->entries == 1u);
    night = find_night("night-02");
    CHECK(test, night != NULL && night->entries == 1u);
    CHECK(test, gap_kit_answers(ANS, ans, MONEY_OUTCOME_READ, "Ushers on 1 event: 2 people, 100.00 EUR"));
    CHECK(test, gap_kit_done_seen(ANS, ans, gap_kit_read_seen()));
    CHECK_EQ_U64(test, gap_kit_facts(), 1u);
    CHECK(test, memcmp(ask_money_bench_costs()->entry[0].said.event, beta_id, sizeof beta_id) == 0);
    CHECK(test, find_gap("crew-02") == NULL);
}

static bool setup_entered_alpha_diff_rates(void) {
    int32_t jan = ask_money_bench_night("2027-01-01");
    if (!setup_base(true) || !link_series(event_a, 1u) || !link_series(event_b, 2u)) return false;
    if (!gap_kit_done_tool(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"")) return false;
    if (!fold_series_rate(jan, 4000, 2000u, 1u) || !fold_series_rate(jan, 6000, 0u, 2u)) return false;
    return fold_event_entry(event_a, ask_money_bench_night("2027-01-02"), 4000, 2000u);
}

static void t_per_event_entered_event_keeps_other_priced(ctest_t *test) {
    static const char ans[] =
        "\"month\":\"2027-01\",\"gap\":\"night-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    uint8_t beta_id[MONEY_COSTS_ID_BYTES];
    const costs_gap *line_gap;
    const costs_gap *night_gap;
    CHECK(test, setup_entered_alpha_diff_rates() && bench_identity(event_b, beta_id));
    line_gap = find_gap("line-1");
    CHECK(test, line_gap != NULL && line_gap->priced && line_gap->vat_known && line_gap->entries == 1u);
    night_gap = find_night("night-02");
    CHECK(test, night_gap != NULL && night_gap->entries == 1u);
    CHECK(test, gap_kit_answers(ANS, ans, MONEY_OUTCOME_READ, "Ushers on 1 event: 2 people, 120.00 EUR"));
    CHECK(test, gap_kit_done_seen(ANS, ans, gap_kit_read_seen()));
    CHECK_EQ_U64(test, gap_kit_facts(), 1u);
    CHECK(test, memcmp(ask_money_bench_costs()->entry[1].said.event, beta_id, sizeof beta_id) == 0);
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[1].said.amount_cents, 12000);
}

CTEST_SUITE("ask_money_gap_nights",
            {"a_line_filled_meanwhile_does_not_move_the_others", t_a_line_filled_meanwhile_does_not_move_the_others},
            {"two_events_per_event_line_and_summary", t_two_events_per_event_line_and_summary},
            {"zero_closes_and_empty_keeps_open_and_none_refused", t_zero_closes_and_empty_keeps_open_and_none_refused},
            {"usual_fills_fitting_and_answered_meanwhile_refused", t_usual_fills_fitting_and_answered_meanwhile_refused},
            {"more_than_eight_lines_returns_remainder", t_more_than_eight_lines_returns_remainder},
            {"mixed_vat_and_unpriced_line_on_night", t_mixed_vat_and_unpriced_line_on_night},
            {"per_event_skips_shift_known_event_and_matches_entries",
             t_per_event_skips_shift_known_event_and_matches_entries},
            {"per_event_entered_event_keeps_other_priced",
             t_per_event_entered_event_keeps_other_priced})
