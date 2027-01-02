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
    ANS = MONEY_TOOL_ANSWER_COST_GAP,
    ARGUMENTS_MAX = 2048
};

static const int64_t call_time_us = 1801526400000000;
static const char night_1[] = "11111111-1111-4111-8111-111111111111";
static const char night_2[] = "22222222-2222-4222-8222-222222222222";
static const char night_3[] = "33333333-3333-4333-8333-333333333333";

static costs_month_scratch gap_scratch;
static costs_gaps gap_out;
static money_sales_shared_sales empty_sales;


static bool has_gap(const char *key) {
    costs_month_input input = {.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                               .first = ask_money_bench_night("2027-01-01"),
                               .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&input, &gap_scratch, &gap_out);
    return costs_gaps_named(&gap_out, core_str_from_cstr(key)) != NULL;
}

typedef struct setup_step {
    uint16_t tool;
    const char *args;
    uint32_t seen;
} setup_step;

static const setup_step month_steps[] = {
    {ADD, "\"name\":\"Cleaning\",\"how\":\"per_hour\"", 0},
    {ADD, "\"name\":\"Power\",\"how\":\"per_month\"", 1},
    {ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\"", 2},
    {ADD, "\"name\":\"Door\",\"how\":\"per_person_night\"", 3},
    {RATE, "\"line\":\"Cleaning\",\"from\":\"2027-01-18\",\"amount\":10,\"vat\":0", 1},
    {CREW, "\"from\":\"2027-01-18\",\"lines\":[{\"line\":\"Cleaning\",\"number\":6}]", 5},
    {RATE, "\"line\":\"Power\",\"from\":\"2027-01-01\",\"amount\":620,\"vat\":0,\"about\":true", 2},
    {RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0", 3},
    {RATE, "\"line\":\"Door\",\"from\":\"2027-01-01\",\"amount\":40,\"vat\":0", 4}};

static bool setup_month(void) {
    static const char *const uuids[3] = {night_1, night_2, night_3};
    static const char *const days[3] = {"2027-01-02", "2027-01-09", "2027-01-16"};
    static const char *const names[3] = {"One", "Two", "Three"};
    if (!ask_money_bench_reset()) return false;
    for (uint32_t idx = 0; idx < 3u; idx++) {
        if (!ask_money_bench_event(uuids[idx], days[idx], 23, 6)) return false;
        if (!ask_money_bench_draft(uuids[idx], names[idx])) return false;
    }
    for (uint32_t idx = 0; idx < sizeof month_steps / sizeof month_steps[0]; idx++) {
        if (!gap_kit_done(month_steps[idx].tool, month_steps[idx].args, month_steps[idx].seen)) return false;
    }
    return true;
}

static bool fold_position(uint8_t number, const char *name) {
    staff_position fact = {.position = number, .pay_cents = 4000};
    memcpy(fact.name, name, strlen(name));
    return ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact, true) == EVTEST_OK;
}

static bool add_positions(void) {
    return fold_position(1, "Bar") && fold_position(2, "Door") &&
           gap_kit_done(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"", 8) &&
           gap_kit_done(POS, "\"line\":\"Door\",\"position\":\"Door\",\"from\":\"2027-01-01\"", 9);
}

static bool done_ans(const char *arguments) {
    return gap_kit_done_tool(ANS, arguments);
}

static void t_answer_line_usual_removes_gap(ctest_t *test) {
    const char *args = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    CHECK(test, setup_month());
    CHECK(test, has_gap("line-1"));
    CHECK(test, gap_kit_answers(ANS, args, MONEY_OUTCOME_READ,
                        "Cleaning on 3 nights: 6 hours, 60.00 EUR each, 180.00 EUR together"));
    CHECK(test, gap_kit_done_seen(ANS, args, gap_kit_read_seen()));
    CHECK_EQ_U64(test, gap_kit_facts(), 3);
    CHECK(test, !has_gap("line-1"));
    CHECK(test, gap_kit_answers(ANS, args, MONEY_OUTCOME_REFUSED, "This is filled in already."));
}

static void t_answer_line_number_and_amount_remove_gap(ctest_t *test) {
    const char *by_num = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":4}]";
    const char *by_amt = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":55}]";
    CHECK(test, setup_month());
    CHECK(test, gap_kit_answers(ANS, by_num, MONEY_OUTCOME_READ, "4 hours, 40.00 EUR each, 120.00 EUR together"));
    CHECK(test, gap_kit_done_seen(ANS, by_num, gap_kit_read_seen()));
    CHECK(test, !has_gap("line-1"));
    CHECK(test, setup_month());
    CHECK(test, gap_kit_answers(ANS, by_amt, MONEY_OUTCOME_READ, "55.00 EUR each, 165.00 EUR together"));
    CHECK(test, gap_kit_done_seen(ANS, by_amt, gap_kit_read_seen()));
    CHECK(test, !has_gap("line-1"));
}

static void t_answer_bill_usual_and_amount_remove_gap(ctest_t *test) {
    const char *by_usual = "\"month\":\"2027-01\",\"gap\":\"bill-2\",\"usual\":true";
    const char *by_amt = "\"month\":\"2027-01\",\"gap\":\"bill-2\",\"answers\":[{\"place\":1,\"amount\":615.4}]";
    CHECK(test, setup_month());
    CHECK(test, has_gap("bill-2"));
    CHECK(test, done_ans(by_usual));
    CHECK(test, !has_gap("bill-2"));
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 62000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.state, MONEY_COSTS_ENTRY_REAL);
    CHECK(test, setup_month());
    CHECK(test, done_ans(by_amt));
    CHECK(test, !has_gap("bill-2"));
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 61540);
}

static void t_answer_crew_omitted_person_enters_zero_and_removes_gap(ctest_t *test) {
    const char *args = "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    CHECK(test, setup_month());
    CHECK(test, add_positions());
    CHECK(test, has_gap("crew-02"));
    CHECK(test, gap_kit_answers(ANS, args, MONEY_OUTCOME_READ, "Bar on 3 nights: 2 people, 100.00 EUR each, 300.00 EUR together"));
    CHECK(test, strstr(gap_kit_said(), "Door on 3 nights: 0.00 EUR each, 0.00 EUR together") != NULL);
    CHECK(test, gap_kit_done_seen(ANS, args, gap_kit_read_seen()));
    CHECK(test, !has_gap("crew-02"));
    CHECK(test, gap_kit_answers(ANS, args, MONEY_OUTCOME_REFUSED, "This is filled in already."));
}

static void t_answer_crew_all_zero_is_refused(ctest_t *test) {
    const char *one_zero = "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":0}]";
    const char *both_zero = "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":0},{\"place\":2,\"number\":0}]";
    CHECK(test, setup_month());
    CHECK(test, add_positions());
    CHECK(test, gap_kit_answers(ANS, one_zero, MONEY_OUTCOME_REFUSED, "at least one line of the crew must have a number above 0"));
    CHECK(test, gap_kit_answers(ANS, both_zero, MONEY_OUTCOME_REFUSED, "at least one line of the crew must have a number above 0"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

typedef struct arg_check {
    const char *args;
    uint8_t wanted;
    const char *words;
} arg_check;

static const arg_check bad_arg_checks[] = {
    {"\"month\":\"2027-01\",\"gap\":\"line-1\"", MONEY_OUTCOME_BAD_ARGUMENTS, "exactly one"},
    {"\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true,\"answers\":[{\"place\":1,\"amount\":10}]",
     MONEY_OUTCOME_BAD_ARGUMENTS, "exactly one"},
    {"\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":false", MONEY_OUTCOME_BAD_ARGUMENTS, "give true"},
    {"\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[]", MONEY_OUTCOME_BAD_ARGUMENTS, "1 to 8 rows"},
    {"\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":1},{\"place\":1,\"number\":2}]",
     MONEY_OUTCOME_BAD_ARGUMENTS, "twice"},
    {"\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":3,\"number\":1}]", MONEY_OUTCOME_REFUSED, "past the lines"},
    {"\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":1.5}]", MONEY_OUTCOME_REFUSED, "whole number from 0 to 9"},
    {"\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":10}]", MONEY_OUTCOME_REFUSED, "whole number from 0 to 9"},
    {"\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"amount\":10}]", MONEY_OUTCOME_REFUSED, "for a crew gap give number"},
    {"\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":2,\"amount\":10}]", MONEY_OUTCOME_REFUSED, "one row with place 1"},
    {"\"month\":\"2027-01\",\"gap\":\"bill-2\",\"answers\":[{\"place\":1,\"number\":2}]", MONEY_OUTCOME_REFUSED, "for a bill gap give amount"},
    {"\"month\":\"2027-01\",\"gap\":\"line-99\",\"answers\":[{\"place\":1,\"amount\":10}]", MONEY_OUTCOME_REFUSED, "This is filled in already."}};

static void t_gap_argument_checks_refuse_bad_combinations(ctest_t *test) {
    CHECK(test, setup_month());
    CHECK(test, add_positions());
    for (uint32_t idx = 0; idx < sizeof bad_arg_checks / sizeof bad_arg_checks[0]; idx++) {
        CHECK(test, gap_kit_answers(ANS, bad_arg_checks[idx].args, bad_arg_checks[idx].wanted, bad_arg_checks[idx].words));
    }
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_seen_rejects_event_race_with_new_look(ctest_t *test) {
    static const char args[] = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    static char confirm[ARGUMENTS_MAX];
    int64_t seen;
    CHECK(test, setup_month());
    CHECK(test, gap_kit_answers(ANS, args, MONEY_OUTCOME_READ, "seen "));
    seen = gap_kit_read_seen();
    CHECK(test, seen >= 0 && ask_money_bench_event("44444444-4444-4444-8444-444444444444", "2027-01-12", 23, 6));
    CHECK(test, ask_money_bench_draft("44444444-4444-4444-8444-444444444444", "Four"));
    (void)snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", args, (long long)seen);
    CHECK(test, gap_kit_answers(ANS, confirm, MONEY_OUTCOME_REFUSED, "New look:"));
    CHECK(test, strstr(gap_kit_said(), "on 4 nights:") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_crew_per_hour_uses_hours_up_to_216(ctest_t *test) {
    static const char ans_ok[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":12.5}]";
    static const char ans_over[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":216.25}]";
    static const char ans_max[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":216}]";
    int64_t seen;
    CHECK(test, setup_month());
    CHECK(test, fold_position(1, "Bartender"));
    CHECK(test, gap_kit_done(POS, "\"line\":\"Cleaning\",\"position\":\"Bartender\",\"from\":\"2027-01-01\"", 6));
    CHECK(test, gap_kit_done(RATE, "\"line\":\"Cleaning\",\"from\":\"2027-01-01\",\"amount\":15,\"vat\":0", 10));
    CHECK(test, gap_kit_answers(ANS, ans_ok, MONEY_OUTCOME_READ, "12.5 hours, 187.50 EUR each"));
    seen = gap_kit_read_seen();
    CHECK(test, gap_kit_answers(ANS, ans_over, MONEY_OUTCOME_REFUSED, "0 to 216"));
    CHECK(test, gap_kit_answers(ANS, ans_max, MONEY_OUTCOME_READ, "216 hours"));
    CHECK(test, gap_kit_done_seen(ANS, ans_ok, seen));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.number, 50);
}

static bool setup_two_events_ushers(void) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 20, 3) || !ask_money_bench_draft(night_1, "One")) return false;
    if (!ask_money_bench_event(night_2, "2027-01-02", 23, 3) || !ask_money_bench_draft(night_2, "Two")) return false;
    return gap_kit_done(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"", 0) && fold_position(1, "Ushers") &&
           gap_kit_done(POS, "\"line\":\"Ushers\",\"position\":\"Ushers\",\"from\":\"2027-01-01\"", 1) &&
           gap_kit_done(RATE, "\"line\":\"Ushers\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0", 2);
}

static void t_crew_per_event_enters_each_live_event(ctest_t *test) {
    static const char ans[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    int64_t seen;
    CHECK(test, setup_two_events_ushers());
    CHECK(test, gap_kit_answers(ANS, ans, MONEY_OUTCOME_READ, "Ushers on 2 events: 2 people, 100.00 EUR each, 200.00 EUR together"));
    seen = gap_kit_read_seen();
    CHECK(test, gap_kit_done_seen(ANS, ans, seen));
    CHECK_EQ_U64(test, gap_kit_facts(), 2);
    CHECK(test, !has_gap("crew-02"));
}

static void t_seen_rejects_venue_shift_race(ctest_t *test) {
    static const char args[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    static char confirm[ARGUMENTS_MAX];
    staff_shift_row shift = {.position = 1, .slot = 1, .flags = STAFF_ROW_ADDED | STAFF_ROW_PAY_FIXED,
                             .person = 42, .pay_cents = 5000};
    int64_t seen;
    CHECK(test, setup_month() && add_positions());
    CHECK(test, gap_kit_answers(ANS, args, MONEY_OUTCOME_READ, "Bar on 3 nights:"));
    seen = gap_kit_read_seen();
    CHECK(test, bench_identity(night_1, shift.event));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &shift, sizeof shift, true) == EVTEST_OK);
    (void)snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", args, (long long)seen);
    CHECK(test, gap_kit_answers(ANS, confirm, MONEY_OUTCOME_REFUSED, "New look:"));
    CHECK(test, strstr(gap_kit_said(), "Door on 1 night:") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static bool setup_sat_sun_clean(void) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 23, 6) || !ask_money_bench_draft(night_1, "Sat")) return false;
    if (!ask_money_bench_event(night_2, "2027-01-03", 23, 6) || !ask_money_bench_draft(night_2, "Sun")) return false;
    return gap_kit_done(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\"", 0) &&
           gap_kit_done(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-10\",\"days\":\"sat\",\"amount\":10,\"vat\":20", 1) &&
           gap_kit_done(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-10\",\"days\":\"sun\",\"amount\":25,\"vat\":0", 2) &&
           gap_kit_done(CREW, "\"from\":\"2027-01-10\",\"lines\":[{\"line\":\"Clean\",\"number\":4}]", 3);
}

static void check_usual_gap_figures(ctest_t *test, const char *key, const char *args, const char *words) {
    CHECK(test, gap_kit_answers(ANS, args, MONEY_OUTCOME_READ, words));
    CHECK(test, gap_kit_done_seen(ANS, args, gap_kit_read_seen()));
    CHECK(test, !has_gap(key));
}

static void t_usual_true_writes_exact_gap_figures(ctest_t *test) {
    const costs_gap *sat;
    const costs_gap *sun;
    CHECK(test, setup_sat_sun_clean());
    CHECK(test, has_gap("line-1"));
    CHECK(test, has_gap("line-1-03"));
    sat = costs_gaps_named(&gap_out, core_str_from_cstr("line-1"));
    sun = costs_gaps_named(&gap_out, core_str_from_cstr("line-1-03"));
    CHECK(test, sat != NULL && sat->suggested);
    CHECK_EQ_I64(test, sat != NULL ? sat->each_cents : -1, 4000);
    CHECK(test, sun != NULL && sun->suggested);
    CHECK_EQ_I64(test, sun != NULL ? sun->each_cents : -1, 10000);
    check_usual_gap_figures(test, "line-1", "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true", "40.00 EUR each, 40.00 EUR together");
    check_usual_gap_figures(test, "line-1-03", "\"month\":\"2027-01\",\"gap\":\"line-1-03\",\"usual\":true", "100.00 EUR each, 100.00 EUR together");
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 4000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000);
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[1].said.amount_cents, 10000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 0);
}

static bool seed_prefixed_events(const char *prefix, uint32_t count) {
    char event_id[40];
    char day[16];
    for (uint32_t idx = 1; idx <= count; idx++) {
        (void)snprintf(event_id, sizeof event_id, "%s-%012u", prefix, idx);
        (void)snprintf(day, sizeof day, "2027-01-%02u", idx);
        if (!ask_money_bench_event(event_id, day, 23, 6) || !ask_money_bench_draft(event_id, "Night")) return false;
    }
    return true;
}

static bool seed_seventy_two_crew(void) {
    char arg[128];
    if (!ask_money_bench_reset() || !seed_prefixed_events("11111111-1111-4111-8111", 9)) return false;
    for (uint32_t idx = 1; idx <= 8; idx++) {
        char role[16];
        (void)snprintf(role, sizeof role, "Role%u", idx);
        (void)snprintf(arg, sizeof arg, "\"name\":\"Role%u\",\"how\":\"per_person_night\"", idx);
        if (!gap_kit_done_tool(ADD, arg) || !fold_position((uint8_t)idx, role)) return false;
        (void)snprintf(arg, sizeof arg, "\"line\":\"Role%u\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0", idx);
        if (!gap_kit_done_tool(RATE, arg)) return false;
    }
    return true;
}

static bool link_all_crew_positions(void) {
    char arg[128];
    for (uint32_t idx = 1; idx <= 8; idx++) {
        (void)snprintf(arg, sizeof arg, "\"line\":\"Role%u\",\"position\":\"Role%u\",\"from\":\"2027-01-01\"", idx, idx);
        if (!gap_kit_done_tool(POS, arg)) return false;
    }
    return true;
}

static void t_crew_seventy_two_entries_split_and_all_answer(ctest_t *test) {
    static const char *const keys[3] = {"crew-01", "crew-04", "crew-07"};
    char req[160];
    CHECK(test, seed_seventy_two_crew() && link_all_crew_positions());
    for (uint32_t idx = 0; idx < 3; idx++) CHECK(test, has_gap(keys[idx]));
    CHECK_EQ_U64(test, gap_out.count, 3);
    for (uint32_t idx = 0; idx < 3; idx++) {
        (void)snprintf(req, sizeof req, "\"month\":\"2027-01\",\"gap\":\"%s\",\"answers\":[{\"place\":1,\"number\":2}]", keys[idx]);
        CHECK(test, done_ans(req));
        CHECK_EQ_U64(test, gap_kit_facts(), 24);
        CHECK(test, !has_gap(keys[idx]));
        if (idx < 2) CHECK(test, has_gap(keys[idx + 1u]));
    }
    CHECK_EQ_U64(test, gap_out.count, 0);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 72);
}

static bool setup_thirty_nights_cleaning(void) {
    if (!ask_money_bench_reset() || !seed_prefixed_events("22222222-2222-4222-8222", 30)) return false;
    return gap_kit_done(ADD, "\"name\":\"Cleaning\",\"how\":\"per_hour\"", 0) &&
           gap_kit_done(RATE, "\"line\":\"Cleaning\",\"from\":\"2027-01-31\",\"amount\":10,\"vat\":0", 1) &&
           gap_kit_done(CREW, "\"from\":\"2027-01-31\",\"lines\":[{\"line\":\"Cleaning\",\"number\":4}]", 2);
}

static void t_line_thirty_nights_split_keeps_later_key(ctest_t *test) {
    static const char first_req[] = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    static const char next_req[] = "\"month\":\"2027-01\",\"gap\":\"line-1-25\",\"usual\":true";
    CHECK(test, setup_thirty_nights_cleaning());
    CHECK(test, has_gap("line-1"));
    CHECK(test, has_gap("line-1-25"));
    CHECK_EQ_U64(test, gap_out.count, 2);
    CHECK(test, done_ans(first_req));
    CHECK_EQ_U64(test, gap_kit_facts(), 24);
    CHECK(test, !has_gap("line-1"));
    CHECK(test, has_gap("line-1-25"));
    CHECK(test, done_ans(next_req));
    CHECK_EQ_U64(test, gap_kit_facts(), 6);
    CHECK(test, !has_gap("line-1-25"));
    CHECK_EQ_U64(test, gap_out.count, 0);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 30);
}

static const char *const mixed_vat_steps[] = {
    "\"name\":\"Bar\",\"how\":\"per_person_night\"",
    "\"name\":\"Door\",\"how\":\"per_person_night\"",
    "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"",
    "\"line\":\"Door\",\"position\":\"Door\",\"from\":\"2027-01-01\"",
    "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20"};
static const uint16_t mixed_vat_tools[] = {ADD, ADD, POS, POS, RATE};

static bool seed_mixed_vat_crew(bool second_rated) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 23, 6) || !ask_money_bench_draft(night_1, "One")) return false;
    if (!fold_position(1, "Bar") || !fold_position(2, "Door")) return false;
    for (uint32_t idx = 0; idx < 5u; idx++) {
        if (!gap_kit_done_tool(mixed_vat_tools[idx], mixed_vat_steps[idx])) return false;
    }
    return !second_rated || gap_kit_done_tool(RATE, "\"line\":\"Door\",\"from\":\"2027-01-01\",\"amount\":40,\"vat\":0");
}

static void check_known_vat_refused(ctest_t *test, const char *crew_vat9) {
    static const char line_wrong[] = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":9,\"usual\":true";
    CHECK(test, seed_mixed_vat_crew(true) && has_gap("crew-02"));
    CHECK(test, gap_out.gap[0].vat_known);
    CHECK(test, gap_kit_answers(ANS, crew_vat9, MONEY_OUTCOME_REFUSED, "already known as 20.00 %"));
    CHECK(test, setup_month() && has_gap("line-1"));
    CHECK(test, gap_kit_answers(ANS, line_wrong, MONEY_OUTCOME_REFUSED, "already known as 0.00 %"));
}

static void t_crew_vat_shared_and_known_vat_refused_when_different(ctest_t *test) {
    static const char crew_vat9[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"vat\":9,\"answers\":[{\"place\":1,\"number\":2}]";
    static const char door_vat9[] =
        "\"month\":\"2027-01\",\"gap\":\"line-2\",\"vat\":9,\"answers\":[{\"place\":1,\"amount\":40}]";
    CHECK(test, seed_mixed_vat_crew(false) && has_gap("line-2") && has_gap("crew-02"));
    CHECK(test, costs_gaps_named(&gap_out, core_str_from_cstr("crew-02"))->vat_known);
    CHECK(test, !costs_gaps_named(&gap_out, core_str_from_cstr("line-2"))->vat_known && done_ans(door_vat9));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 900);
    CHECK(test, gap_kit_answers(ANS, crew_vat9, MONEY_OUTCOME_REFUSED, "already known as 20.00 %"));
    check_known_vat_refused(test, crew_vat9);
}

static void t_row_vat_applies_per_line_and_refusals_name_line(ctest_t *test) {
    static const char door_ok[] =
        "\"month\":\"2027-01\",\"gap\":\"line-2\",\"answers\":[{\"place\":1,\"amount\":40,\"vat\":9}]";
    static const char door_missing[] = "\"month\":\"2027-01\",\"gap\":\"line-2\",\"answers\":[{\"place\":1,\"amount\":40}]";
    static const char door_twice[] =
        "\"month\":\"2027-01\",\"gap\":\"line-2\",\"vat\":20,\"answers\":[{\"place\":1,\"amount\":40,\"vat\":9}]";
    static const char bar_differs[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2,\"vat\":9}]";
    static const char bar_same[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2,\"vat\":20}]";
    CHECK(test, seed_mixed_vat_crew(false) && has_gap("crew-02") && has_gap("line-2"));
    CHECK(test, gap_kit_answers(ANS, bar_differs, MONEY_OUTCOME_REFUSED, "Bar on 2027-01-02: vat is already known as 20.00 %"));
    CHECK(test, gap_kit_answers(ANS, door_missing, MONEY_OUTCOME_REFUSED, "Door on 2027-01-02: vat is not known for this line"));
    CHECK(test, gap_kit_answers(ANS, door_twice, MONEY_OUTCOME_REFUSED, "give the VAT once, at the top or in the rows"));
    CHECK(test, done_ans(door_ok) && done_ans(bar_same));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 900);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 2000);
}

static bool has_gap_in(const char *first_day, const char *key) {
    costs_month_input input = {.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                               .first = ask_money_bench_night(first_day),
                               .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&input, &gap_scratch, &gap_out);
    return costs_gaps_named(&gap_out, core_str_from_cstr(key)) != NULL;
}

static void t_bill_and_line_accept_row_vat(ctest_t *test) {
    static const char bill_row[] =
        "\"month\":\"2027-02\",\"gap\":\"bill-1\",\"answers\":[{\"place\":1,\"amount\":120,\"vat\":9}]";
    static const char line_row[] =
        "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":55,\"vat\":9}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, gap_kit_done_tool(ADD, "\"name\":\"Gas\",\"how\":\"per_month\""));
    CHECK(test, has_gap_in("2027-02-01", "bill-1") && !gap_out.gap[0].vat_known && done_ans(bill_row));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 900);
    CHECK(test, setup_month() && has_gap("line-1"));
    CHECK(test, gap_kit_answers(ANS, line_row, MONEY_OUTCOME_REFUSED, "Cleaning on 2027-01-02: vat is already known as 0.00 %"));
}

CTEST_SUITE("ask_money_gap_answer",
            {"answer_line_usual_removes_gap", t_answer_line_usual_removes_gap},
            {"answer_line_number_and_amount_remove_gap", t_answer_line_number_and_amount_remove_gap},
            {"answer_bill_usual_and_amount_remove_gap", t_answer_bill_usual_and_amount_remove_gap},
            {"answer_crew_omitted_person_enters_zero_and_removes_gap",
             t_answer_crew_omitted_person_enters_zero_and_removes_gap},
            {"answer_crew_all_zero_is_refused", t_answer_crew_all_zero_is_refused},
            {"gap_argument_checks_refuse_bad_combinations", t_gap_argument_checks_refuse_bad_combinations},
            {"seen_rejects_event_race_with_new_look", t_seen_rejects_event_race_with_new_look},
            {"seen_rejects_venue_shift_race", t_seen_rejects_venue_shift_race},
            {"crew_per_hour_uses_hours_up_to_216", t_crew_per_hour_uses_hours_up_to_216},
            {"crew_per_event_enters_each_live_event", t_crew_per_event_enters_each_live_event},
            {"usual_true_writes_exact_gap_figures", t_usual_true_writes_exact_gap_figures},
            {"crew_seventy_two_entries_split_and_all_answer", t_crew_seventy_two_entries_split_and_all_answer},
            {"line_thirty_nights_split_keeps_later_key", t_line_thirty_nights_split_keeps_later_key},
            {"crew_vat_shared_and_known_vat_refused_when_different",
             t_crew_vat_shared_and_known_vat_refused_when_different},
            {"row_vat_applies_per_line_and_refusals_name_line",
             t_row_vat_applies_per_line_and_refusals_name_line},
            {"bill_and_line_accept_row_vat", t_bill_and_line_accept_row_vat})
