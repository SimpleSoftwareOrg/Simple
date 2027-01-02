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
    CREW = MONEY_TOOL_SET_USUAL_CREW,
    ANS = MONEY_TOOL_ANSWER_COST_GAP,
    ARGUMENTS_MAX = 2048
};

static const int64_t call_time_us = 1801526400000000;
static const char night_1[] = "11111111-1111-4111-8111-111111111111";
static const char night_2[] = "22222222-2222-4222-8222-222222222222";
static const char night_3[] = "33333333-3333-4333-8333-333333333333";

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static uint8_t outcome;
static uint32_t facts;
static costs_month_scratch gap_scratch;
static costs_gaps gap_out;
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

static bool done(uint16_t tool, const char *arguments, uint32_t seen) {
    static char yes[ARGUMENTS_MAX];
    (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%u", arguments, seen);
    return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

static bool has_gap(const char *key) {
    costs_month_input in = {.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                            .first = ask_money_bench_night("2027-01-01"),
                            .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&in, &gap_scratch, &gap_out);
    return costs_gaps_named(&gap_out, core_str_from_cstr(key)) != NULL;
}

static bool setup_month(void) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 23, 6) || !ask_money_bench_draft(night_1, "One")) return false;
    if (!ask_money_bench_event(night_2, "2027-01-09", 23, 6) || !ask_money_bench_draft(night_2, "Two")) return false;
    if (!ask_money_bench_event(night_3, "2027-01-16", 23, 6) || !ask_money_bench_draft(night_3, "Three")) return false;
    return done(ADD, "\"name\":\"Cleaning\",\"how\":\"per_hour\"", 0) &&
           done(ADD, "\"name\":\"Power\",\"how\":\"per_month\"", 1) &&
           done(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\"", 2) &&
           done(ADD, "\"name\":\"Door\",\"how\":\"per_person_night\"", 3) &&
           done(RATE, "\"line\":\"Cleaning\",\"from\":\"2027-01-18\",\"amount\":10,\"vat\":0", 1) &&
           done(CREW, "\"from\":\"2027-01-18\",\"lines\":[{\"line\":\"Cleaning\",\"number\":6}]", 5) &&
           done(RATE, "\"line\":\"Power\",\"from\":\"2027-01-01\",\"amount\":620,\"vat\":0,\"about\":true", 2) &&
           done(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0", 3) &&
           done(RATE, "\"line\":\"Door\",\"from\":\"2027-01-01\",\"amount\":40,\"vat\":0", 4);
}

static bool fold_position(uint8_t number, const char *name) {
    staff_position fact = {.position = number, .pay_cents = 4000};
    memcpy(fact.name, name, strlen(name));
    return ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact, true) == EVTEST_OK;
}

static bool add_positions(void) {
    return fold_position(1, "Bar") && fold_position(2, "Door") &&
           done(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"", 8) &&
           done(POS, "\"line\":\"Door\",\"position\":\"Door\",\"from\":\"2027-01-01\"", 9);
}

static void t_answer_line_usual_removes_gap(ctest_t *test) {
    const char *args = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    CHECK(test, setup_month());
    CHECK(test, has_gap("line-1"));
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_READ,
                        "Cleaning on 3 nights: 6 hours, 60.00 EUR each, 180.00 EUR together"));
    CHECK(test, done(ANS, args, 9));
    CHECK_EQ_U64(test, facts, 3);
    CHECK(test, !has_gap("line-1"));
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_REFUSED, "This is filled in already."));
}

static void t_answer_line_number_and_amount_remove_gap(ctest_t *test) {
    const char *by_num = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":4}]";
    const char *by_amt = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":55}]";
    CHECK(test, setup_month());
    CHECK(test, answers(ANS, by_num, MONEY_OUTCOME_READ, "4 hours, 40.00 EUR each, 120.00 EUR together"));
    CHECK(test, done(ANS, by_num, 9));
    CHECK(test, !has_gap("line-1"));
    CHECK(test, setup_month());
    CHECK(test, answers(ANS, by_amt, MONEY_OUTCOME_READ, "55.00 EUR each, 165.00 EUR together"));
    CHECK(test, done(ANS, by_amt, 9));
    CHECK(test, !has_gap("line-1"));
}

static void t_answer_bill_usual_and_amount_remove_gap(ctest_t *test) {
    const char *by_usual = "\"month\":\"2027-01\",\"gap\":\"bill-2\",\"usual\":true";
    const char *by_amt = "\"month\":\"2027-01\",\"gap\":\"bill-2\",\"answers\":[{\"place\":1,\"amount\":615.4}]";
    CHECK(test, setup_month());
    CHECK(test, has_gap("bill-2"));
    CHECK(test, done(ANS, by_usual, 9));
    CHECK(test, !has_gap("bill-2"));
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 62000);
    CHECK(test, setup_month());
    CHECK(test, done(ANS, by_amt, 9));
    CHECK(test, !has_gap("bill-2"));
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 61540);
}

static void t_answer_crew_omitted_person_enters_zero_and_removes_gap(ctest_t *test) {
    const char *args = "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    CHECK(test, setup_month());
    CHECK(test, add_positions());
    CHECK(test, has_gap("crew-02"));
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_READ, "Bar on 3 nights: 2 people, 100.00 EUR each, 300.00 EUR together"));
    CHECK(test, strstr(said, "Door on 3 nights: 0.00 EUR each, 0.00 EUR together") != NULL);
    CHECK(test, done(ANS, args, 11));
    CHECK(test, !has_gap("crew-02"));
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_REFUSED, "This is filled in already."));
}

static void t_answer_crew_all_zero_is_refused(ctest_t *test) {
    const char *one_zero = "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":0}]";
    const char *both_zero = "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":0},{\"place\":2,\"number\":0}]";
    CHECK(test, setup_month());
    CHECK(test, add_positions());
    CHECK(test, answers(ANS, one_zero, MONEY_OUTCOME_REFUSED, "at least one line of the crew must have a number above 0"));
    CHECK(test, answers(ANS, both_zero, MONEY_OUTCOME_REFUSED, "at least one line of the crew must have a number above 0"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_gap_argument_checks_refuse_bad_combinations(ctest_t *test) {
    CHECK(test, setup_month());
    CHECK(test, add_positions());
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\"", MONEY_OUTCOME_BAD_ARGUMENTS, "exactly one"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true,\"answers\":[{\"place\":1,\"amount\":10}]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "exactly one"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":false",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "give true"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "1 to 8 rows"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":1},{\"place\":1,\"number\":2}]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "twice"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":3,\"number\":1}]",
                        MONEY_OUTCOME_REFUSED, "past the lines"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":1.5}]",
                        MONEY_OUTCOME_REFUSED, "whole number from 0 to 9"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":10}]",
                        MONEY_OUTCOME_REFUSED, "whole number from 0 to 9"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"amount\":10}]",
                        MONEY_OUTCOME_REFUSED, "for a crew gap give number"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":2,\"amount\":10}]",
                        MONEY_OUTCOME_REFUSED, "one row with place 1"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"bill-2\",\"answers\":[{\"place\":1,\"number\":2}]",
                        MONEY_OUTCOME_REFUSED, "for a bill gap give amount"));
    CHECK(test, answers(ANS, "\"month\":\"2027-01\",\"gap\":\"line-99\",\"answers\":[{\"place\":1,\"amount\":10}]",
                        MONEY_OUTCOME_REFUSED, "This is filled in already."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

CTEST_SUITE("ask_money_gap_answer",
            {"answer_line_usual_removes_gap", t_answer_line_usual_removes_gap},
            {"answer_line_number_and_amount_remove_gap", t_answer_line_number_and_amount_remove_gap},
            {"answer_bill_usual_and_amount_remove_gap", t_answer_bill_usual_and_amount_remove_gap},
            {"answer_crew_omitted_person_enters_zero_and_removes_gap",
             t_answer_crew_omitted_person_enters_zero_and_removes_gap},
            {"answer_crew_all_zero_is_refused", t_answer_crew_all_zero_is_refused},
            {"gap_argument_checks_refuse_bad_combinations", t_gap_argument_checks_refuse_bad_combinations})
