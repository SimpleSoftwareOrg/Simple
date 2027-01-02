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
    COST = MONEY_TOOL_SET_COST,
    FILL = MONEY_TOOL_FILL_COSTS,
    ANS = MONEY_TOOL_ANSWER_COST_GAP,
    ARGUMENTS_MAX = 2048
};

static const int64_t call_time_us = 1801526400000000;
static const char night_1[] = "11111111-1111-4111-8111-111111111111";
static const char night_2[] = "22222222-2222-4222-8222-222222222222";

static costs_month_scratch cure_scratch;
static costs_gaps cure_gaps;
static money_sales_shared_sales empty_sales;


static bool link_series(const char *uuid, uint8_t tag) {
    calendar_put_event_series link = {0};
    link.series_id[0] = tag;
    return bench_identity(uuid, link.event_id) &&
           ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK;
}

typedef struct cure_rate_spec {
    uint32_t line;
    int32_t since;
    uint16_t vat;
    uint8_t paid;
    uint8_t series;
} cure_rate_spec;

static bool fold_rate(const cure_rate_spec *spec) {
    money_costs_rate_set rate = {.fact = ask_money_bench_costs()->last_fact + 1u, .line = spec->line,
                                 .since_day = spec->since, .amount_days = MONEY_COSTS_WEEKDAYS_ALL,
                                 .vat = spec->vat, .paid = spec->paid, .state = MONEY_COSTS_RATE_IS_SET};
    if (spec->series != 0u) rate.series[0] = spec->series;
    for (uint32_t weekday = 0; weekday < MONEY_COSTS_WEEKDAYS; weekday++) rate.amounts[weekday] = 1000;
    return ask_money_bench_fold(MONEY_COSTS_RATE_SET, &rate, sizeof rate, true) == EVTEST_OK;
}

static void find_cure_gaps(int32_t first_day) {
    costs_month_input input = {.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                               .first = first_day, .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&input, &cure_scratch, &cure_gaps);
}

static bool setup_pair(const char *first_name, const char *second_name, uint8_t first_tag, uint8_t second_tag) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 20, 2) || !ask_money_bench_draft(night_1, first_name)) return false;
    if (!ask_money_bench_event(night_2, "2027-01-02", 23, 2) || !ask_money_bench_draft(night_2, second_name)) return false;
    return link_series(night_1, first_tag) && link_series(night_2, second_tag);
}

static bool confirm_seen(uint16_t tool, const char *req, int64_t seen, const char *words) {
    static char confirm[ARGUMENTS_MAX];
    (void)snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", req, (long long)seen);
    return gap_kit_answers(tool, confirm, MONEY_OUTCOME_REFUSED, words);
}

static const uint16_t bar_light_tools[] = {ADD, ADD, POS, POS, RATE, RATE};
static const char *const bar_light_args[] = {
    "\"name\":\"Bar\",\"how\":\"per_person_night\"",
    "\"name\":\"Light\",\"how\":\"per_person_night\"",
    "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"",
    "\"line\":\"Light\",\"position\":\"Light\",\"from\":\"2027-01-01\"",
    "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20,\"paid\":\"cash\"",
    "\"line\":\"Light\",\"from\":\"2027-01-01\",\"amount\":40,\"vat\":9,\"paid\":\"cash\""};

static bool setup_bar_and_light(bool rate_light) {
    staff_position bar_pos = {.position = 1u, .pay_cents = 4000, .name = "Bar"};
    staff_position light_pos = {.position = 2u, .pay_cents = 4000, .name = "Light"};
    uint32_t steps = rate_light ? 6u : 5u;
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 23, 6) || !ask_money_bench_draft(night_1, "Sat")) return false;
    if (ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &bar_pos, sizeof bar_pos, true) != EVTEST_OK) return false;
    if (ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &light_pos, sizeof light_pos, true) != EVTEST_OK) return false;
    for (uint32_t index = 0u; index < steps; index++) {
        if (!gap_kit_done_tool(bar_light_tools[index], bar_light_args[index])) return false;
    }
    return true;
}

static void t_answer_gap_number_never_ignores_given_vat(ctest_t *test) {
    const char *req = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":9,\"answers\":[{\"place\":1,\"number\":4}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\""));
    CHECK(test, gap_kit_done_tool(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-10\",\"amount\":10,\"vat\":20,\"paid\":\"cash\""));
    CHECK(test, gap_kit_answers(ANS, req, MONEY_OUTCOME_REFUSED, "already known as 20.00 %"));
}

static void t_correcting_entry_by_number_keeps_old_vat_and_paid(ctest_t *test) {
    const char *save = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Clean\",\"date\":\"2027-01-02\",\"number\":5}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\""));
    CHECK(test, gap_kit_done_tool(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-01\",\"amount\":10,\"vat\":20,\"paid\":\"cash\""));
    CHECK(test, gap_kit_done_tool(COST, "\"line\":\"Clean\",\"date\":\"2027-01-02\",\"amount\":50,\"vat\":9,\"paid\":\"bank\""));
    CHECK(test, gap_kit_done_tool(FILL, save));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.paid, MONEY_COSTS_PAID_BANK);
}

static bool cancel_event(const char *uuid) {
    uint8_t event_id[MONEY_VENUE_ID_BYTES];
    calendar_event_set core;
    if (!bench_identity(uuid, event_id)) return false;
    const money_venue_event *found = money_venue_event_of(ask_money_bench_venue(), event_id);
    if (found == NULL) return false;
    core = found->core;
    core.status = 3u;
    return ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core, true) == EVTEST_OK;
}

static void t_fill_cancelled_event_keeps_series_vat_and_paid(ctest_t *test) {
    const char *req = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Door\",\"date\":\"2027-01-02\",\"amount\":150}]";
    int32_t since = ask_money_bench_night("2026-12-01");
    const cure_rate_spec general_rate = {1u, since, 900u, MONEY_COSTS_PAID_BANK, 0u};
    const cure_rate_spec series_rate = {1u, since, 2000u, MONEY_COSTS_PAID_CASH, 5u};
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, link_series(night_1, 5u) && cancel_event(night_1));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Door\",\"how\":\"per_person_event\""));
    CHECK(test, fold_rate(&general_rate));
    CHECK(test, fold_rate(&series_rate));
    CHECK(test, gap_kit_done_tool(FILL, req));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid, MONEY_COSTS_PAID_CASH);
}

static void t_two_paid_same_vat_known_and_refuses_other_vat(ctest_t *test) {
    const char *wrong = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":0,\"answers\":[{\"place\":1,\"amount\":100}]";
    const char *valid_req = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":100}]";
    int32_t jan = ask_money_bench_night("2027-01-01");
    const cure_rate_spec first = {1u, jan, 2000u, MONEY_COSTS_PAID_CASH, 2u};
    const cure_rate_spec second = {1u, jan, 2000u, MONEY_COSTS_PAID_BANK, 3u};
    CHECK(test, setup_pair("A", "B", 2u, 3u));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Crew\",\"how\":\"per_person_night\""));
    CHECK(test, fold_rate(&first));
    CHECK(test, fold_rate(&second));
    find_cure_gaps(jan);
    CHECK_EQ_U64(test, cure_gaps.count, 1u);
    CHECK(test, cure_gaps.gap[0].vat_known);
    CHECK(test, gap_kit_answers(ANS, wrong, MONEY_OUTCOME_REFUSED, "already known as 20.00 %"));
    CHECK(test, gap_kit_done_tool(ANS, valid_req));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid, MONEY_COSTS_PAID_UNSAID);
}

static bool fold_line(uint32_t number, uint8_t how) {
    char arg[64];
    (void)snprintf(arg, sizeof arg, "\"name\":\"L%02u\",\"how\":\"%s\"",
                   number, how == MONEY_COSTS_PER_NIGHT ? "per_night" : "per_person_night");
    return gap_kit_done_tool(ADD, arg);
}

static void t_missing_key_when_over_64_gaps_tells_to_answer_first(ctest_t *test) {
    char event_id[40];
    char day[16];
    int32_t late = ask_money_bench_night("2027-01-26");
    const char *req = "\"month\":\"2027-01\",\"gap\":\"line-48-25\",\"answers\":[{\"place\":1,\"amount\":10}]";
    const char *want = "There are more questions than fit on one page. Answer the first ones, then look again.";
    CHECK(test, ask_money_bench_reset());
    for (uint32_t index = 1u; index <= 48u; index++) {
        const cure_rate_spec rate = {index, late, 0u, MONEY_COSTS_PAID_UNSAID, 0u};
        CHECK(test, fold_line(index, MONEY_COSTS_PER_NIGHT));
        CHECK(test, fold_rate(&rate));
    }
    for (uint32_t day_num = 1u; day_num <= 25u; day_num++) {
        (void)snprintf(event_id, sizeof event_id, "33333333-3333-4333-8333-%012u", day_num);
        (void)snprintf(day, sizeof day, "2027-01-%02u", day_num);
        CHECK(test, ask_money_bench_event(event_id, day, 23, 6) && ask_money_bench_draft(event_id, "Night"));
    }
    CHECK(test, gap_kit_answers(ANS, req, MONEY_OUTCOME_REFUSED, want));
}

static bool setup_ushers_pair(void) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 20, 2) || !ask_money_bench_draft(night_1, "A")) return false;
    if (!ask_money_bench_event(night_2, "2027-01-02", 23, 2) || !ask_money_bench_draft(night_2, "B")) return false;
    return gap_kit_done_tool(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"") &&
           gap_kit_done_tool(RATE, "\"line\":\"Ushers\",\"from\":\"2027-01-10\",\"amount\":10,\"vat\":20");
}

static void check_seen_cancelled_gap(ctest_t *test) {
    const char *gap_req = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":4}]";
    int64_t seen;
    CHECK(test, setup_ushers_pair());
    CHECK(test, gap_kit_answers(ANS, gap_req, MONEY_OUTCOME_READ, "seen "));
    seen = gap_kit_read_seen();
    CHECK(test, cancel_event(night_2));
    CHECK(test, confirm_seen(ANS, gap_req, seen, "New look:"));
}

static bool setup_bar_shift_case(void) {
    staff_position pos = {.position = 1u, .pay_cents = 4000, .name = "Bar"};
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 23, 6) || !ask_money_bench_draft(night_1, "Sat")) return false;
    if (!gap_kit_done_tool(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\"")) return false;
    if (ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &pos, sizeof pos, true) != EVTEST_OK) return false;
    return gap_kit_done_tool(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"") &&
           gap_kit_done_tool(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20");
}

static void check_seen_added_shift_and_cancel(ctest_t *test) {
    const char *fill_req = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Bar\",\"date\":\"2027-01-02\",\"number\":2}]";
    staff_shift_row shift = {.position = 1u, .slot = 1u, .flags = STAFF_ROW_ADDED | STAFF_ROW_PAY_FIXED,
                             .person = 42u, .pay_cents = 5000};
    int64_t seen;
    CHECK(test, setup_bar_shift_case());
    CHECK(test, gap_kit_answers(FILL, fill_req, MONEY_OUTCOME_READ, "seen "));
    seen = gap_kit_read_seen();
    CHECK(test, bench_identity(night_1, shift.event));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &shift, sizeof shift, true) == EVTEST_OK);
    CHECK(test, confirm_seen(FILL, fill_req, seen, "New look:"));
    CHECK(test, gap_kit_answers(FILL, fill_req, MONEY_OUTCOME_READ, "seen "));
    seen = gap_kit_read_seen();
    CHECK(test, cancel_event(night_1));
    CHECK(test, confirm_seen(FILL, fill_req, seen, "New look:"));
}

static void t_seen_rejects_cancelled_event_and_added_shift(ctest_t *test) {
    check_seen_cancelled_gap(test);
    check_seen_added_shift_and_cancel(test);
}

static void t_share_of_door_with_position_answerable_as_line(ctest_t *test) {
    staff_position pos = {.position = 1u, .pay_cents = 4000, .name = "Door"};
    const char *ans = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":100}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"DoorShare\",\"how\":\"share_of_door\""));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &pos, sizeof pos, true) == EVTEST_OK);
    CHECK(test, gap_kit_done_tool(POS, "\"line\":\"DoorShare\",\"position\":\"Door\",\"from\":\"2027-01-01\""));
    CHECK(test, gap_kit_done_tool(RATE, "\"line\":\"DoorShare\",\"from\":\"2027-01-01\",\"amount\":15,\"vat\":20"));
    CHECK(test, gap_kit_done_tool(ANS, ans));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 10000);
}

static bool setup_door_refusal_case(void) {
    staff_position pos = {.position = 1u, .pay_cents = 4000, .name = "Door"};
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-09", 23, 6) || !ask_money_bench_draft(night_1, "Sat")) return false;
    if (!gap_kit_done_tool(ADD, "\"name\":\"Door\",\"how\":\"per_person_night\"")) return false;
    if (ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &pos, sizeof pos, true) != EVTEST_OK) return false;
    return gap_kit_done_tool(POS, "\"line\":\"Door\",\"position\":\"Door\",\"from\":\"2027-01-01\"") &&
           gap_kit_done_tool(RATE, "\"line\":\"Door\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20");
}

static void t_gap_refusal_names_line_and_day_not_row_number(ctest_t *test) {
    const char *req = "\"month\":\"2027-01\",\"gap\":\"crew-09\",\"vat\":9,\"answers\":[{\"place\":1,\"number\":2}]";
    const char *bad_people = "\"month\":\"2027-01\",\"gap\":\"crew-09\",\"answers\":[{\"place\":1,\"number\":20}]";
    CHECK(test, setup_door_refusal_case());
    CHECK(test, gap_kit_answers(ANS, req, MONEY_OUTCOME_REFUSED, "Door on 2027-01-09: vat is already known as 20.00 %"));
    CHECK(test, strstr(gap_kit_said(), "row ") == NULL);
    CHECK(test, gap_kit_answers(ANS, bad_people, MONEY_OUTCOME_REFUSED, "Door: people must be a whole number from 0 to 9."));
    CHECK(test, strstr(gap_kit_said(), "row ") == NULL);
}

static void t_over_24_events_on_one_night_says_use_set_cost(ctest_t *test) {
    char event_id[40];
    const char *req = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":1}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Stage\",\"how\":\"per_person_event\""));
    CHECK(test, gap_kit_done_tool(RATE, "\"line\":\"Stage\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20"));
    for (uint32_t index = 1u; index <= 25u; index++) {
        (void)snprintf(event_id, sizeof event_id, "44444444-4444-4444-8444-%012u", index);
        CHECK(test, ask_money_bench_event(event_id, "2027-01-09", 20, 1) && ask_money_bench_draft(event_id, "Set"));
    }
    CHECK(test, gap_kit_answers(ANS, req, MONEY_OUTCOME_REFUSED, "use set_cost for each event of this night."));
}

static void t_unknown_line_name_appears_once_in_refusal(ctest_t *test) {
    const char *req = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Ghost\",\"date\":\"2027-01-02\",\"amount\":10}]";
    const char *first;
    CHECK(test, ask_money_bench_reset());
    CHECK(test, gap_kit_answers(FILL, req, MONEY_OUTCOME_REFUSED, "Ghost"));
    first = strstr(gap_kit_said(), "Ghost");
    CHECK(test, first != NULL && strstr(first + 5, "Ghost") == NULL);
}

static bool setup_per_event_fits(void) {
    const cure_rate_spec first = {1u, ask_money_bench_night("2027-01-10"), 2000u, MONEY_COSTS_PAID_CASH, 1u};
    const cure_rate_spec second = {1u, ask_money_bench_night("2027-01-15"), 0u, MONEY_COSTS_PAID_BANK, 2u};
    money_costs_usual_set usual = {.fact = 0u, .line = 1u, .since_day = ask_money_bench_night("2027-01-10"),
                                   .number = 8u, .days = MONEY_COSTS_WEEKDAYS_ALL, .state = MONEY_COSTS_USUAL_IS_SET};
    if (!setup_pair("Early", "Late", 1u, 2u)) return false;
    if (!gap_kit_done_tool(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"")) return false;
    if (!fold_rate(&first) || !fold_rate(&second)) return false;
    usual.fact = ask_money_bench_costs()->last_fact + 1u;
    return ask_money_bench_fold(MONEY_COSTS_USUAL_SET, &usual, sizeof usual, true) == EVTEST_OK;
}

static void t_per_event_different_event_fits_suggest_nothing_and_price_each(ctest_t *test) {
    const char *by_num = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":2}]";
    const char *by_usual = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    CHECK(test, setup_per_event_fits());
    find_cure_gaps(ask_money_bench_night("2027-01-01"));
    CHECK_EQ_U64(test, cure_gaps.count, 1u);
    CHECK(test, !cure_gaps.gap[0].suggested);
    CHECK(test, gap_kit_answers(ANS, by_usual, MONEY_OUTCOME_REFUSED, "no usual suggestion"));
    CHECK(test, gap_kit_done_tool(ANS, by_num));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 0u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid, MONEY_COSTS_PAID_CASH);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.paid, MONEY_COSTS_PAID_BANK);
}

static void check_unused_top_vat_two_rates(ctest_t *test, const char *req, const char *want) {
    int32_t jan = ask_money_bench_night("2027-01-01");
    const cure_rate_spec first = {1u, jan, 2000u, MONEY_COSTS_PAID_CASH, 1u};
    const cure_rate_spec second = {1u, jan, 900u, MONEY_COSTS_PAID_CASH, 2u};
    CHECK(test, setup_pair("E1", "E2", 1u, 2u));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Power\",\"how\":\"per_night\""));
    CHECK(test, fold_rate(&first));
    CHECK(test, fold_rate(&second));
    CHECK(test, gap_kit_answers(ANS, req, MONEY_OUTCOME_REFUSED, want));
}

static void check_unused_top_vat_one_rate(ctest_t *test, const char *req, const char *want) {
    const cure_rate_spec single = {1u, ask_money_bench_night("2027-01-10"), 2000u, MONEY_COSTS_PAID_CASH, 0u};
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Power\",\"how\":\"per_night\""));
    CHECK(test, fold_rate(&single));
    CHECK(test, gap_kit_answers(ANS, req, MONEY_OUTCOME_REFUSED, want));
}

static void check_unused_top_vat_bill_and_crew(ctest_t *test, const char *want) {
    const char *bill_req = "\"month\":\"2027-02\",\"gap\":\"bill-1\",\"vat\":20,\"answers\":[{\"place\":1,\"amount\":100,\"vat\":9}]";
    const char *crew_req = "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"vat\":0,"
                           "\"answers\":[{\"place\":1,\"number\":2,\"vat\":20},{\"place\":2,\"number\":0,\"vat\":9}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Gas\",\"how\":\"per_month\""));
    CHECK(test, gap_kit_answers(ANS, bill_req, MONEY_OUTCOME_REFUSED, want));
    CHECK(test, setup_bar_and_light(true));
    CHECK(test, gap_kit_answers(ANS, crew_req, MONEY_OUTCOME_REFUSED, want));
}

static void t_unused_top_vat_refused_for_line_bill_and_crew(ctest_t *test) {
    const char *line_req = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":9,\"answers\":[{\"place\":1,\"amount\":100,\"vat\":20}]";
    const char *want = "give the VAT once, at the top or in the rows.";
    check_unused_top_vat_two_rates(test, line_req, want);
    check_unused_top_vat_one_rate(test, line_req, want);
    check_unused_top_vat_bill_and_crew(test, want);
}

static void check_split_crew(ctest_t *test) {
    const costs_gap *crew = costs_gaps_named(&cure_gaps, core_str_from_cstr("crew-02"));
    CHECK(test, crew != NULL);
    if (crew == NULL) return;
    CHECK(test, crew->priced);
    CHECK_EQ_U64(test, crew->n_lines, 1u);
    CHECK_EQ_U64(test, crew->line[0], 1u);
}

static void check_split_light(ctest_t *test) {
    const costs_gap *light = costs_gaps_named(&cure_gaps, core_str_from_cstr("line-2"));
    CHECK(test, light != NULL);
    if (light == NULL) return;
    CHECK(test, !light->priced);
    CHECK(test, !light->vat_known);
}

static void t_crew_with_unpriced_splits_into_crew_and_line_amount(ctest_t *test) {
    int32_t jan = ask_money_bench_night("2027-01-01");
    CHECK(test, setup_bar_and_light(false));
    find_cure_gaps(jan);
    CHECK_EQ_U64(test, cure_gaps.count, 2u);
    check_split_crew(test);
    check_split_light(test);
    CHECK(test, gap_kit_done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]"));
    CHECK(test, gap_kit_done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"line-2\",\"answers\":[{\"place\":1,\"amount\":50,\"vat\":9}]"));
    find_cure_gaps(jan);
    CHECK_EQ_U64(test, cure_gaps.count, 0u);
}

static bool setup_equal_and_diff_vat_lines(int32_t jan) {
    const cure_rate_spec eq_first = {2u, jan, 2000u, MONEY_COSTS_PAID_CASH, 1u};
    const cure_rate_spec eq_second = {2u, jan, 2000u, MONEY_COSTS_PAID_BANK, 2u};
    const cure_rate_spec diff_first = {3u, jan, 2000u, MONEY_COSTS_PAID_CASH, 1u};
    const cure_rate_spec diff_second = {3u, jan, 900u, MONEY_COSTS_PAID_CASH, 2u};
    if (!setup_pair("E1", "E2", 1u, 2u)) return false;
    if (!gap_kit_done_tool(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\"")) return false;
    if (!gap_kit_done_tool(ADD, "\"name\":\"EqualVat\",\"how\":\"per_person_night\"")) return false;
    if (!gap_kit_done_tool(ADD, "\"name\":\"DiffVat\",\"how\":\"per_person_night\"")) return false;
    return fold_rate(&eq_first) && fold_rate(&eq_second) && fold_rate(&diff_first) && fold_rate(&diff_second);
}

static void t_unpriced_hours_and_two_prices_equal_or_diff_vat(ctest_t *test) {
    const costs_gap *equal_gap;
    const costs_gap *diff_gap;
    int32_t jan = ask_money_bench_night("2027-01-01");
    CHECK(test, setup_equal_and_diff_vat_lines(jan));
    find_cure_gaps(jan);
    equal_gap = costs_gaps_named(&cure_gaps, core_str_from_cstr("line-2"));
    diff_gap = costs_gaps_named(&cure_gaps, core_str_from_cstr("line-3"));
    CHECK(test, equal_gap != NULL && !equal_gap->priced && equal_gap->vat_known);
    CHECK(test, diff_gap != NULL && !diff_gap->priced && !diff_gap->vat_known);
    CHECK(test, gap_kit_done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"line-2\",\"answers\":[{\"place\":1,\"amount\":100}]"));
    CHECK(test, gap_kit_done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"line-3\",\"answers\":[{\"place\":1,\"amount\":100,\"vat\":9}]"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid, MONEY_COSTS_PAID_UNSAID);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900u);
}

static bool setup_mixed_per_event(int32_t jan) {
    const char *night_3 = "33333333-3333-4333-8333-333333333333";
    const cure_rate_spec first = {1u, jan, 2000u, MONEY_COSTS_PAID_CASH, 1u};
    const cure_rate_spec third = {1u, jan, 900u, MONEY_COSTS_PAID_BANK, 3u};
    if (!setup_pair("E1", "E2", 1u, 2u)) return false;
    if (!ask_money_bench_event(night_3, "2027-01-09", 23, 2) || !ask_money_bench_draft(night_3, "E3")) return false;
    if (!link_series(night_3, 3u)) return false;
    return gap_kit_done_tool(ADD, "\"name\":\"Stage\",\"how\":\"per_person_event\"") && fold_rate(&first) && fold_rate(&third);
}

static void t_per_event_mixed_known_and_unknown_vat_accepts_row_vat(ctest_t *test) {
    const costs_gap *stage_gap;
    int32_t jan = ask_money_bench_night("2027-01-01");
    CHECK(test, setup_mixed_per_event(jan));
    find_cure_gaps(jan);
    stage_gap = costs_gaps_named(&cure_gaps, core_str_from_cstr("line-1"));
    CHECK(test, stage_gap != NULL && !stage_gap->priced && !stage_gap->vat_known);
    CHECK(test, gap_kit_done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":50,\"vat\":9}]"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900u);
}

CTEST_SUITE("ask_money_gap_cure",
            {"answer_gap_number_never_ignores_given_vat", t_answer_gap_number_never_ignores_given_vat},
            {"correcting_entry_by_number_keeps_old_vat_and_paid", t_correcting_entry_by_number_keeps_old_vat_and_paid},
            {"fill_cancelled_event_keeps_series_vat_and_paid", t_fill_cancelled_event_keeps_series_vat_and_paid},
            {"two_paid_same_vat_known_and_refuses_other_vat", t_two_paid_same_vat_known_and_refuses_other_vat},
            {"missing_key_when_over_64_gaps_tells_to_answer_first",
             t_missing_key_when_over_64_gaps_tells_to_answer_first},
            {"seen_rejects_cancelled_event_and_added_shift",
             t_seen_rejects_cancelled_event_and_added_shift},
            {"share_of_door_with_position_answerable_as_line",
             t_share_of_door_with_position_answerable_as_line},
            {"gap_refusal_names_line_and_day_not_row_number",
             t_gap_refusal_names_line_and_day_not_row_number},
            {"over_24_events_on_one_night_says_use_set_cost",
             t_over_24_events_on_one_night_says_use_set_cost},
            {"unknown_line_name_appears_once_in_refusal",
             t_unknown_line_name_appears_once_in_refusal},
            {"per_event_different_event_fits_suggest_nothing_and_price_each",
             t_per_event_different_event_fits_suggest_nothing_and_price_each},
            {"unused_top_vat_refused_for_line_bill_and_crew",
             t_unused_top_vat_refused_for_line_bill_and_crew},
            {"crew_with_unpriced_splits_into_crew_and_line_amount",
             t_crew_with_unpriced_splits_into_crew_and_line_amount},
            {"unpriced_hours_and_two_prices_equal_or_diff_vat",
             t_unpriced_hours_and_two_prices_equal_or_diff_vat},
            {"per_event_mixed_known_and_unknown_vat_accepts_row_vat",
             t_per_event_mixed_known_and_unknown_vat_accepts_row_vat})
