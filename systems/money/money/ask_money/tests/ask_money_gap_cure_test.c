#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"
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

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static uint8_t outcome;
static uint32_t facts;
static costs_month_scratch cure_scratch;
static costs_gaps cure_gaps;
static money_sales_shared_sales empty_sales;

static void keep(const unsigned char *payload, uint32_t bytes) {
    money_answered_money answered;
    uint32_t length = bytes - (uint32_t)sizeof answered;
    memcpy(&answered, payload, sizeof answered);
    outcome = answered.outcome;
    if (length > ASK_MONEY_TEXT_BYTES) length = 0;
    memcpy(said, payload + sizeof answered, length);
    said[length] = 0;
}

static bool read_outputs(void) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint32_t outputs = ask_money_bench_outputs();
    said[0] = 0;
    outcome = 0;
    facts = 0;
    for (uint32_t index = 0; index < outputs; index++) {
        bool answer = ask_money_bench_output_kind(index) == MONEY_ANSWERED_MONEY;
        if (!answer) facts++;
        else if (index + 1u != outputs) return false;
        if (answer && ask_money_bench_output_payload(index, &payload, &bytes)) keep(payload, bytes);
    }
    return outcome != 0;
}

static bool answers(uint16_t tool, const char *arguments, uint8_t wanted, const char *words) {
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    if (ask_money_bench_step(tool, whole, call_time_us) != EVTEST_OK || !read_outputs()) return false;
    if (wanted != MONEY_OUTCOME_CHANGED && facts != 0) return false;
    return outcome == wanted && strstr(said, words) != NULL;
}

static bool done_seen(uint16_t tool, const char *arguments, int64_t seen) {
    static char yes[ARGUMENTS_MAX];
    (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%lld", arguments, (long long)seen);
    return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

static int64_t read_seen_value(void) {
    const char *mark = strstr(said, "seen ");
    int64_t value = 0;
    if (mark == NULL) return -1;
    mark += 5;
    while (*mark >= '0' && *mark <= '9') {
        value = value * 10 + (int64_t)(*mark - '0');
        mark++;
    }
    return value;
}

static bool done_tool(uint16_t tool, const char *arguments) {
    if (!answers(tool, arguments, MONEY_OUTCOME_READ, "seen ")) return false;
    return done_seen(tool, arguments, read_seen_value());
}

static bool link_series(const char *uuid, uint8_t tag) {
    calendar_put_event_series link = {0};
    link.series_id[0] = tag;
    return bench_identity(uuid, link.event_id) &&
           ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK;
}

static bool fold_rate(uint32_t line, int32_t since, uint16_t vat, uint8_t paid, uint8_t series) {
    money_costs_rate_set rate = {.fact = ask_money_bench_costs()->last_fact + 1u, .line = line,
                                 .since_day = since, .amount_days = MONEY_COSTS_WEEKDAYS_ALL,
                                 .vat = vat, .paid = paid, .state = MONEY_COSTS_RATE_IS_SET};
    if (series != 0u) rate.series[0] = series;
    for (uint32_t wd = 0; wd < MONEY_COSTS_WEEKDAYS; wd++) rate.amounts[wd] = 1000;
    return ask_money_bench_fold(MONEY_COSTS_RATE_SET, &rate, sizeof rate, true) == EVTEST_OK;
}

static void t_answer_gap_number_never_ignores_given_vat(ctest_t *test) {
    const char *req = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":9,\"answers\":[{\"place\":1,\"number\":4}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, done_tool(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\""));
    CHECK(test, done_tool(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-10\",\"amount\":10,\"vat\":20,\"paid\":\"cash\""));
    CHECK(test, answers(ANS, req, MONEY_OUTCOME_REFUSED, "already known as 20.00 %"));
}

static void t_correcting_entry_by_number_keeps_old_vat_and_paid(ctest_t *test) {
    const char *save = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Clean\",\"date\":\"2027-01-02\",\"number\":5}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, done_tool(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\""));
    CHECK(test, done_tool(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-01\",\"amount\":10,\"vat\":20,\"paid\":\"cash\""));
    CHECK(test, done_tool(COST, "\"line\":\"Clean\",\"date\":\"2027-01-02\",\"amount\":50,\"vat\":9,\"paid\":\"bank\""));
    CHECK(test, done_tool(FILL, save));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.paid, MONEY_COSTS_PAID_BANK);
}

static bool cancel_event(const char *uuid) {
    uint8_t id[MONEY_VENUE_ID_BYTES];
    calendar_event_set core;
    if (!bench_identity(uuid, id)) return false;
    const money_venue_event *found = money_venue_event_of(ask_money_bench_venue(), id);
    if (found == NULL) return false;
    core = found->core;
    core.status = 3u;
    return ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core, true) == EVTEST_OK;
}

static void t_fill_cancelled_event_keeps_series_vat_and_paid(ctest_t *test) {
    const char *req = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Door\",\"date\":\"2027-01-02\",\"amount\":150}]";
    int32_t since = ask_money_bench_night("2026-12-01");
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, link_series(night_1, 5u) && cancel_event(night_1));
    CHECK(test, done_tool(ADD, "\"name\":\"Door\",\"how\":\"per_person_event\""));
    CHECK(test, fold_rate(1u, since, 900u, MONEY_COSTS_PAID_BANK, 0u));
    CHECK(test, fold_rate(1u, since, 2000u, MONEY_COSTS_PAID_CASH, 5u));
    CHECK(test, done_tool(FILL, req));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid, MONEY_COSTS_PAID_CASH);
}

static void t_two_paid_same_vat_known_and_refuses_other_vat(ctest_t *test) {
    const char *wrong = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":0,\"answers\":[{\"place\":1,\"amount\":100}]";
    const char *ok = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":100}]";
    int32_t jan = ask_money_bench_night("2027-01-01");
    costs_month_input in;
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 20, 2) && ask_money_bench_draft(night_1, "A"));
    CHECK(test, ask_money_bench_event(night_2, "2027-01-02", 23, 2) && ask_money_bench_draft(night_2, "B"));
    CHECK(test, link_series(night_1, 2u) && link_series(night_2, 3u));
    CHECK(test, done_tool(ADD, "\"name\":\"Crew\",\"how\":\"per_person_night\""));
    CHECK(test, fold_rate(1u, jan, 2000u, MONEY_COSTS_PAID_CASH, 2u));
    CHECK(test, fold_rate(1u, jan, 2000u, MONEY_COSTS_PAID_BANK, 3u));
    in = (costs_month_input){.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                             .first = jan, .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&in, &cure_scratch, &cure_gaps);
    CHECK(test, cure_gaps.count == 1u && cure_gaps.gap[0].vat_known);
    CHECK(test, answers(ANS, wrong, MONEY_OUTCOME_REFUSED, "already known as 20.00 %"));
    CHECK(test, done_tool(ANS, ok));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid, MONEY_COSTS_PAID_UNSAID);
}

static bool fold_line(uint32_t number, uint8_t how) {
    char arg[64];
    (void)snprintf(arg, sizeof arg, "\"name\":\"L%02u\",\"how\":\"%s\"",
                   number, how == MONEY_COSTS_PER_NIGHT ? "per_night" : "per_person_night");
    return done_tool(ADD, arg);
}

static void t_missing_key_when_over_64_gaps_tells_to_answer_first(ctest_t *test) {
    char id[40];
    char day[16];
    int32_t late = ask_money_bench_night("2027-01-26");
    const char *req = "\"month\":\"2027-01\",\"gap\":\"line-48-25\",\"answers\":[{\"place\":1,\"amount\":10}]";
    const char *want = "There are more questions than fit on one page. Answer the first ones, then look again.";
    CHECK(test, ask_money_bench_reset());
    for (uint32_t i = 1u; i <= 48u; i++) {
        CHECK(test, fold_line(i, MONEY_COSTS_PER_NIGHT));
        CHECK(test, fold_rate(i, late, 0u, MONEY_COSTS_PAID_UNSAID, 0u));
    }
    for (uint32_t d = 1u; d <= 25u; d++) {
        (void)snprintf(id, sizeof id, "33333333-3333-4333-8333-%012u", d);
        (void)snprintf(day, sizeof day, "2027-01-%02u", d);
        CHECK(test, ask_money_bench_event(id, day, 23, 6) && ask_money_bench_draft(id, "Night"));
    }
    CHECK(test, answers(ANS, req, MONEY_OUTCOME_REFUSED, want));
}

static void t_seen_rejects_cancelled_event_and_added_shift(ctest_t *test) {
    const char *gap_req = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":4}]";
    const char *fill_req = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Bar\",\"date\":\"2027-01-02\",\"number\":2}]";
    staff_shift_row shift = {.position = 1u, .slot = 1u, .flags = STAFF_ROW_ADDED | STAFF_ROW_PAY_FIXED,
                             .person = 42u, .pay_cents = 5000};
    staff_position pos = {.position = 1u, .pay_cents = 4000, .name = "Bar"};
    static char confirm[ARGUMENTS_MAX];
    int64_t seen;
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 20, 2) && ask_money_bench_draft(night_1, "A"));
    CHECK(test, ask_money_bench_event(night_2, "2027-01-02", 23, 2) && ask_money_bench_draft(night_2, "B"));
    CHECK(test, done_tool(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\""));
    CHECK(test, done_tool(RATE, "\"line\":\"Ushers\",\"from\":\"2027-01-10\",\"amount\":10,\"vat\":20"));
    CHECK(test, answers(ANS, gap_req, MONEY_OUTCOME_READ, "seen "));
    seen = read_seen_value();
    CHECK(test, cancel_event(night_2));
    (void)snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", gap_req, (long long)seen);
    CHECK(test, answers(ANS, confirm, MONEY_OUTCOME_REFUSED, "New look:"));
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, done_tool(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\""));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &pos, sizeof pos, true) == EVTEST_OK);
    CHECK(test, done_tool(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\""));
    CHECK(test, done_tool(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20"));
    CHECK(test, answers(FILL, fill_req, MONEY_OUTCOME_READ, "seen "));
    seen = read_seen_value();
    CHECK(test, bench_identity(night_1, shift.event));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &shift, sizeof shift, true) == EVTEST_OK);
    (void)snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", fill_req, (long long)seen);
    CHECK(test, answers(FILL, confirm, MONEY_OUTCOME_REFUSED, "New look:"));
    CHECK(test, answers(FILL, fill_req, MONEY_OUTCOME_READ, "seen "));
    seen = read_seen_value();
    CHECK(test, cancel_event(night_1));
    (void)snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", fill_req, (long long)seen);
    CHECK(test, answers(FILL, confirm, MONEY_OUTCOME_REFUSED, "New look:"));
}

static void t_share_of_door_with_position_answerable_as_line(ctest_t *test) {
    staff_position pos = {.position = 1u, .pay_cents = 4000, .name = "Door"};
    const char *ans = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":100}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, done_tool(ADD, "\"name\":\"DoorShare\",\"how\":\"share_of_door\""));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &pos, sizeof pos, true) == EVTEST_OK);
    CHECK(test, done_tool(POS, "\"line\":\"DoorShare\",\"position\":\"Door\",\"from\":\"2027-01-01\""));
    CHECK(test, done_tool(RATE, "\"line\":\"DoorShare\",\"from\":\"2027-01-01\",\"amount\":15,\"vat\":20"));
    CHECK(test, done_tool(ANS, ans));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 10000);
}

static void t_gap_refusal_names_line_and_day_not_row_number(ctest_t *test) {
    staff_position pos = {.position = 1u, .pay_cents = 4000, .name = "Door"};
    const char *req = "\"month\":\"2027-01\",\"gap\":\"crew-09\",\"vat\":9,\"answers\":[{\"place\":1,\"number\":2}]";
    const char *bad_people = "\"month\":\"2027-01\",\"gap\":\"crew-09\",\"answers\":[{\"place\":1,\"number\":20}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-09", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, done_tool(ADD, "\"name\":\"Door\",\"how\":\"per_person_night\""));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &pos, sizeof pos, true) == EVTEST_OK);
    CHECK(test, done_tool(POS, "\"line\":\"Door\",\"position\":\"Door\",\"from\":\"2027-01-01\""));
    CHECK(test, done_tool(RATE, "\"line\":\"Door\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20"));
    CHECK(test, answers(ANS, req, MONEY_OUTCOME_REFUSED, "Door on 2027-01-09: vat is already known as 20.00 %"));
    CHECK(test, strstr(said, "row ") == NULL);
    CHECK(test, answers(ANS, bad_people, MONEY_OUTCOME_REFUSED, "Door: people must be a whole number from 0 to 9."));
    CHECK(test, strstr(said, "row ") == NULL);
}

static void t_over_24_events_on_one_night_says_use_set_cost(ctest_t *test) {
    char id[40];
    const char *req = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":1}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, done_tool(ADD, "\"name\":\"Stage\",\"how\":\"per_person_event\""));
    CHECK(test, done_tool(RATE, "\"line\":\"Stage\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20"));
    for (uint32_t i = 1u; i <= 25u; i++) {
        (void)snprintf(id, sizeof id, "44444444-4444-4444-8444-%012u", i);
        CHECK(test, ask_money_bench_event(id, "2027-01-09", 20, 1) && ask_money_bench_draft(id, "Set"));
    }
    CHECK(test, answers(ANS, req, MONEY_OUTCOME_REFUSED, "use set_cost for each event of this night."));
}

static void t_unknown_line_name_appears_once_in_refusal(ctest_t *test) {
    const char *req = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Ghost\",\"date\":\"2027-01-02\",\"amount\":10}]";
    const char *first;
    CHECK(test, ask_money_bench_reset());
    CHECK(test, answers(FILL, req, MONEY_OUTCOME_REFUSED, "Ghost"));
    first = strstr(said, "Ghost");
    CHECK(test, first != NULL && strstr(first + 5, "Ghost") == NULL);
}

static void t_per_event_different_event_fits_suggest_nothing_and_price_each(ctest_t *test) {
    const char *by_num = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":2}]";
    const char *by_usual = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    int32_t jan = ask_money_bench_night("2027-01-01");
    money_costs_usual_set usual = {.fact = 0u, .line = 1u, .since_day = ask_money_bench_night("2027-01-10"),
                                   .number = 8u, .days = MONEY_COSTS_WEEKDAYS_ALL, .state = MONEY_COSTS_USUAL_IS_SET};
    costs_month_input in;
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 20, 2) && ask_money_bench_draft(night_1, "Early"));
    CHECK(test, ask_money_bench_event(night_2, "2027-01-02", 23, 2) && ask_money_bench_draft(night_2, "Late"));
    CHECK(test, link_series(night_1, 1u) && link_series(night_2, 2u));
    CHECK(test, done_tool(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\""));
    CHECK(test, fold_rate(1u, ask_money_bench_night("2027-01-10"), 2000u, MONEY_COSTS_PAID_CASH, 1u));
    CHECK(test, fold_rate(1u, ask_money_bench_night("2027-01-15"), 0u, MONEY_COSTS_PAID_BANK, 2u));
    usual.fact = ask_money_bench_costs()->last_fact + 1u;
    CHECK(test, ask_money_bench_fold(MONEY_COSTS_USUAL_SET, &usual, sizeof usual, true) == EVTEST_OK);
    in = (costs_month_input){.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                             .first = jan, .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&in, &cure_scratch, &cure_gaps);
    CHECK(test, cure_gaps.count == 1u && !cure_gaps.gap[0].suggested);
    CHECK(test, answers(ANS, by_usual, MONEY_OUTCOME_REFUSED, "no usual suggestion"));
    CHECK(test, done_tool(ANS, by_num));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 0u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid, MONEY_COSTS_PAID_CASH);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.paid, MONEY_COSTS_PAID_BANK);
}

static void t_unused_top_vat_refused_for_line_bill_and_crew(ctest_t *test) {
    int32_t jan = ask_money_bench_night("2027-01-01");
    const char *want = "give the VAT once, at the top or in the rows.";
    staff_position p1 = {.position = 1u, .pay_cents = 4000, .name = "Bar"};
    staff_position p2 = {.position = 2u, .pay_cents = 4000, .name = "Light"};
    CHECK(test, ask_money_bench_reset() && ask_money_bench_event(night_1, "2027-01-02", 20, 2) &&
                ask_money_bench_draft(night_1, "E1") && ask_money_bench_event(night_2, "2027-01-02", 23, 2) &&
                ask_money_bench_draft(night_2, "E2") && link_series(night_1, 1u) && link_series(night_2, 2u));
    CHECK(test, done_tool(ADD, "\"name\":\"Power\",\"how\":\"per_night\""));
    CHECK(test, fold_rate(1u, jan, 2000u, MONEY_COSTS_PAID_CASH, 1u) && fold_rate(1u, jan, 900u, MONEY_COSTS_PAID_CASH, 2u));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":9,\"answers\":[{\"place\":1,\"amount\":100,\"vat\":20}]",
                        MONEY_OUTCOME_REFUSED, want));
    CHECK(test, ask_money_bench_reset() && ask_money_bench_event(night_1, "2027-01-02", 23, 6) &&
                ask_money_bench_draft(night_1, "Sat") && done_tool(ADD, "\"name\":\"Power\",\"how\":\"per_night\""));
    CHECK(test, fold_rate(1u, ask_money_bench_night("2027-01-10"), 2000u, MONEY_COSTS_PAID_CASH, 0u));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":9,\"answers\":[{\"place\":1,\"amount\":100,\"vat\":20}]",
                        MONEY_OUTCOME_REFUSED, want));
    CHECK(test, ask_money_bench_reset() && done_tool(ADD, "\"name\":\"Gas\",\"how\":\"per_month\""));
    CHECK(test, answers(ANS, "\"month\":\"2027-02\",\"gap\":\"bill-1\",\"vat\":20,\"answers\":[{\"place\":1,\"amount\":100,\"vat\":9}]",
                        MONEY_OUTCOME_REFUSED, want));
    CHECK(test, ask_money_bench_reset() && ask_money_bench_event(night_1, "2027-01-02", 23, 6) &&
                ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &p1, sizeof p1, true) == EVTEST_OK &&
                ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &p2, sizeof p2, true) == EVTEST_OK);
    CHECK(test, done_tool(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\"") &&
                done_tool(ADD, "\"name\":\"Light\",\"how\":\"per_person_night\""));
    CHECK(test, done_tool(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"") &&
                done_tool(POS, "\"line\":\"Light\",\"position\":\"Light\",\"from\":\"2027-01-01\"") &&
                done_tool(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20,\"paid\":\"cash\"") &&
                done_tool(RATE, "\"line\":\"Light\",\"from\":\"2027-01-01\",\"amount\":40,\"vat\":9,\"paid\":\"cash\""));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"vat\":0,\"answers\":[{\"place\":1,\"number\":2,\"vat\":20},{\"place\":2,\"number\":0,\"vat\":9}]",
                        MONEY_OUTCOME_REFUSED, want));
}

static void t_crew_with_unpriced_splits_into_crew_and_line_amount(ctest_t *test) {
    staff_position p1 = {.position = 1u, .pay_cents = 4000, .name = "Bar"};
    staff_position p2 = {.position = 2u, .pay_cents = 4000, .name = "Light"};
    int32_t jan = ask_money_bench_night("2027-01-01");
    costs_month_input in;
    const costs_gap *crew;
    const costs_gap *light;
    CHECK(test, ask_money_bench_reset() && ask_money_bench_event(night_1, "2027-01-02", 23, 6) &&
                ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &p1, sizeof p1, true) == EVTEST_OK &&
                ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &p2, sizeof p2, true) == EVTEST_OK);
    CHECK(test, done_tool(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\"") &&
                done_tool(ADD, "\"name\":\"Light\",\"how\":\"per_person_night\""));
    CHECK(test, done_tool(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"") &&
                done_tool(POS, "\"line\":\"Light\",\"position\":\"Light\",\"from\":\"2027-01-01\"") &&
                done_tool(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20,\"paid\":\"cash\""));
    in = (costs_month_input){.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                             .first = jan, .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&in, &cure_scratch, &cure_gaps);
    crew = costs_gaps_named(&cure_gaps, core_str_from_cstr("crew-02"));
    light = costs_gaps_named(&cure_gaps, core_str_from_cstr("line-2"));
    CHECK(test, cure_gaps.count == 2u && crew != NULL && crew->priced && crew->n_lines == 1u && crew->line[0] == 1u);
    CHECK(test, light != NULL && !light->priced && !light->vat_known);
    CHECK(test, done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]"));
    CHECK(test, done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"line-2\",\"answers\":[{\"place\":1,\"amount\":50,\"vat\":9}]"));
    costs_gaps_find(&in, &cure_scratch, &cure_gaps);
    CHECK_EQ_U64(test, cure_gaps.count, 0u);
}

static void t_unpriced_hours_and_two_prices_equal_or_diff_vat(ctest_t *test) {
    int32_t jan = ask_money_bench_night("2027-01-01");
    costs_month_input in;
    CHECK(test, ask_money_bench_reset() && ask_money_bench_event(night_1, "2027-01-02", 20, 2) &&
                ask_money_bench_draft(night_1, "E1") && ask_money_bench_event(night_2, "2027-01-02", 23, 2) &&
                ask_money_bench_draft(night_2, "E2") && link_series(night_1, 1u) && link_series(night_2, 2u));
    CHECK(test, done_tool(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\""));
    CHECK(test, done_tool(ADD, "\"name\":\"EqualVat\",\"how\":\"per_person_night\""));
    CHECK(test, done_tool(ADD, "\"name\":\"DiffVat\",\"how\":\"per_person_night\""));
    CHECK(test, fold_rate(2u, jan, 2000u, MONEY_COSTS_PAID_CASH, 1u) && fold_rate(2u, jan, 2000u, MONEY_COSTS_PAID_BANK, 2u));
    CHECK(test, fold_rate(3u, jan, 2000u, MONEY_COSTS_PAID_CASH, 1u) && fold_rate(3u, jan, 900u, MONEY_COSTS_PAID_CASH, 2u));
    in = (costs_month_input){.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                             .first = jan, .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&in, &cure_scratch, &cure_gaps);
    CHECK(test, !costs_gaps_named(&cure_gaps, core_str_from_cstr("line-2"))->priced &&
                costs_gaps_named(&cure_gaps, core_str_from_cstr("line-2"))->vat_known);
    CHECK(test, !costs_gaps_named(&cure_gaps, core_str_from_cstr("line-3"))->priced &&
                !costs_gaps_named(&cure_gaps, core_str_from_cstr("line-3"))->vat_known);
    CHECK(test, done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"line-2\",\"answers\":[{\"place\":1,\"amount\":100}]"));
    CHECK(test, done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"line-3\",\"answers\":[{\"place\":1,\"amount\":100,\"vat\":9}]"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000u);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid, MONEY_COSTS_PAID_UNSAID);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900u);
}

static void t_per_event_mixed_known_and_unknown_vat_accepts_row_vat(ctest_t *test) {
    int32_t jan = ask_money_bench_night("2027-01-01");
    costs_month_input in;
    CHECK(test, ask_money_bench_reset() && ask_money_bench_event(night_1, "2027-01-02", 20, 2) &&
                ask_money_bench_draft(night_1, "E1") && ask_money_bench_event(night_2, "2027-01-02", 23, 2) &&
                ask_money_bench_draft(night_2, "E2") && ask_money_bench_event("33333333-3333-4333-8333-333333333333", "2027-01-09", 23, 2) &&
                ask_money_bench_draft("33333333-3333-4333-8333-333333333333", "E3"));
    CHECK(test, link_series(night_1, 1u) && link_series(night_2, 2u) &&
                link_series("33333333-3333-4333-8333-333333333333", 3u));
    CHECK(test, done_tool(ADD, "\"name\":\"Stage\",\"how\":\"per_person_event\""));
    CHECK(test, fold_rate(1u, jan, 2000u, MONEY_COSTS_PAID_CASH, 1u) && fold_rate(1u, jan, 900u, MONEY_COSTS_PAID_BANK, 3u));
    in = (costs_month_input){.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                             .first = jan, .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&in, &cure_scratch, &cure_gaps);
    CHECK(test, !costs_gaps_named(&cure_gaps, core_str_from_cstr("line-1"))->priced &&
                !costs_gaps_named(&cure_gaps, core_str_from_cstr("line-1"))->vat_known);
    CHECK(test, done_tool(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":50,\"vat\":9}]"));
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
