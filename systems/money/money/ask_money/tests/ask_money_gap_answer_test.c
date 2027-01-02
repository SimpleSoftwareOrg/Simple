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

static int64_t read_seen_value(void) {
    const char *mark = strstr(said, "seen ");
    int64_t value = 0;
    if (mark == NULL) return -1;
    mark += 5;
    if (*mark < '0' || *mark > '9') return -1;
    while (*mark >= '0' && *mark <= '9') {
        value = value * 10 + (int64_t)(*mark - '0');
        mark++;
    }
    return value;
}

static bool done_seen(uint16_t tool, const char *arguments, int64_t seen) {
    static char yes[ARGUMENTS_MAX];
    (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%lld", arguments, (long long)seen);
    return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

static bool done_ans(const char *arguments) {
    if (!answers(ANS, arguments, MONEY_OUTCOME_READ, "seen ")) return false;
    return done_seen(ANS, arguments, read_seen_value());
}

static void t_answer_line_usual_removes_gap(ctest_t *test) {
    const char *args = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    CHECK(test, setup_month());
    CHECK(test, has_gap("line-1"));
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_READ,
                        "Cleaning on 3 nights: 6 hours, 60.00 EUR each, 180.00 EUR together"));
    CHECK(test, done_seen(ANS, args, read_seen_value()));
    CHECK_EQ_U64(test, facts, 3);
    CHECK(test, !has_gap("line-1"));
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_REFUSED, "This is filled in already."));
}

static void t_answer_line_number_and_amount_remove_gap(ctest_t *test) {
    const char *by_num = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"number\":4}]";
    const char *by_amt = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":55}]";
    CHECK(test, setup_month());
    CHECK(test, answers(ANS, by_num, MONEY_OUTCOME_READ, "4 hours, 40.00 EUR each, 120.00 EUR together"));
    CHECK(test, done_seen(ANS, by_num, read_seen_value()));
    CHECK(test, !has_gap("line-1"));
    CHECK(test, setup_month());
    CHECK(test, answers(ANS, by_amt, MONEY_OUTCOME_READ, "55.00 EUR each, 165.00 EUR together"));
    CHECK(test, done_seen(ANS, by_amt, read_seen_value()));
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
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_READ, "Bar on 3 nights: 2 people, 100.00 EUR each, 300.00 EUR together"));
    CHECK(test, strstr(said, "Door on 3 nights: 0.00 EUR each, 0.00 EUR together") != NULL);
    CHECK(test, done_seen(ANS, args, read_seen_value()));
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

static void t_seen_rejects_event_race_with_new_look(ctest_t *test) {
    static const char args[] = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    static char confirm[ARGUMENTS_MAX];
    int64_t seen;
    CHECK(test, setup_month());
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_READ, "seen "));
    seen = read_seen_value();
    CHECK(test, seen >= 0 && ask_money_bench_event("44444444-4444-4444-8444-444444444444", "2027-01-12", 23, 6));
    CHECK(test, ask_money_bench_draft("44444444-4444-4444-8444-444444444444", "Four"));
    (void)snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", args, (long long)seen);
    CHECK(test, answers(ANS, confirm, MONEY_OUTCOME_REFUSED, "New look:"));
    CHECK(test, strstr(said, "on 4 nights:") != NULL);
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
    CHECK(test, done(POS, "\"line\":\"Cleaning\",\"position\":\"Bartender\",\"from\":\"2027-01-01\"", 6));
    CHECK(test, done(RATE, "\"line\":\"Cleaning\",\"from\":\"2027-01-01\",\"amount\":15,\"vat\":0", 10));
    CHECK(test, answers(ANS, ans_ok, MONEY_OUTCOME_READ, "12.5 hours, 187.50 EUR each"));
    seen = read_seen_value();
    CHECK(test, answers(ANS, ans_over, MONEY_OUTCOME_REFUSED, "0 to 216"));
    CHECK(test, answers(ANS, ans_max, MONEY_OUTCOME_READ, "216 hours"));
    CHECK(test, done_seen(ANS, ans_ok, seen));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.number, 50);
}

static void t_crew_per_event_enters_each_live_event(ctest_t *test) {
    static const char ans[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    int64_t seen;
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 20, 3) && ask_money_bench_draft(night_1, "One"));
    CHECK(test, ask_money_bench_event(night_2, "2027-01-02", 23, 3) && ask_money_bench_draft(night_2, "Two"));
    CHECK(test, done(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"", 0));
    CHECK(test, fold_position(1, "Ushers"));
    CHECK(test, done(POS, "\"line\":\"Ushers\",\"position\":\"Ushers\",\"from\":\"2027-01-01\"", 1));
    CHECK(test, done(RATE, "\"line\":\"Ushers\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0", 2));
    CHECK(test, answers(ANS, ans, MONEY_OUTCOME_READ, "Ushers on 2 events: 2 people, 100.00 EUR each, 200.00 EUR together"));
    seen = read_seen_value();
    CHECK(test, done_seen(ANS, ans, seen));
    CHECK_EQ_U64(test, facts, 2);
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
    CHECK(test, answers(ANS, args, MONEY_OUTCOME_READ, "Bar on 3 nights:"));
    seen = read_seen_value();
    CHECK(test, bench_identity(night_1, shift.event));
    CHECK(test, ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &shift, sizeof shift, true) == EVTEST_OK);
    (void)snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", args, (long long)seen);
    CHECK(test, answers(ANS, confirm, MONEY_OUTCOME_REFUSED, "New look:"));
    CHECK(test, strstr(said, "Door on 1 night:") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_usual_true_writes_exact_gap_figures(ctest_t *test) {
    static const char sat_args[] = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    static const char sun_args[] = "\"month\":\"2027-01\",\"gap\":\"line-1-03\",\"usual\":true";
    const costs_gap *sat;
    const costs_gap *sun;
    CHECK(test, ask_money_bench_reset());
    CHECK(test, ask_money_bench_event(night_1, "2027-01-02", 23, 6) && ask_money_bench_draft(night_1, "Sat"));
    CHECK(test, ask_money_bench_event(night_2, "2027-01-03", 23, 6) && ask_money_bench_draft(night_2, "Sun"));
    CHECK(test, done(ADD, "\"name\":\"Clean\",\"how\":\"per_hour\"", 0));
    CHECK(test, done(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-10\",\"days\":\"sat\",\"amount\":10,\"vat\":20", 1));
    CHECK(test, done(RATE, "\"line\":\"Clean\",\"from\":\"2027-01-10\",\"days\":\"sun\",\"amount\":25,\"vat\":0", 2));
    CHECK(test, done(CREW, "\"from\":\"2027-01-10\",\"lines\":[{\"line\":\"Clean\",\"number\":4}]", 3));
    CHECK(test, has_gap("line-1") && has_gap("line-1-03"));
    sat = costs_gaps_named(&gap_out, core_str_from_cstr("line-1"));
    sun = costs_gaps_named(&gap_out, core_str_from_cstr("line-1-03"));
    CHECK(test, sat != NULL && sat->suggested && sat->each_cents == 4000);
    CHECK(test, sun != NULL && sun->suggested && sun->each_cents == 10000);
    CHECK(test, answers(ANS, sat_args, MONEY_OUTCOME_READ, "40.00 EUR each, 40.00 EUR together"));
    CHECK(test, done_seen(ANS, sat_args, read_seen_value()));
    CHECK(test, answers(ANS, sun_args, MONEY_OUTCOME_READ, "100.00 EUR each, 100.00 EUR together"));
    CHECK(test, done_seen(ANS, sun_args, read_seen_value()));
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 4000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000);
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[1].said.amount_cents, 10000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 0);
    CHECK(test, !has_gap("line-1") && !has_gap("line-1-03"));
}

static bool done_tool(uint16_t tool, const char *arguments) {
    if (!answers(tool, arguments, MONEY_OUTCOME_READ, "seen ")) return false;
    return done_seen(tool, arguments, read_seen_value());
}

static bool seed_crew_events(uint32_t count) {
    char id[40];
    char day[16];
    for (uint32_t idx = 1; idx <= count; idx++) {
        (void)snprintf(id, sizeof id, "11111111-1111-4111-8111-%012u", idx);
        (void)snprintf(day, sizeof day, "2027-01-%02u", idx);
        if (!ask_money_bench_event(id, day, 23, 6) || !ask_money_bench_draft(id, "Night")) return false;
    }
    return true;
}

static bool seed_seventy_two_crew(void) {
    char arg[128];
    if (!ask_money_bench_reset() || !seed_crew_events(9)) return false;
    for (uint32_t idx = 1; idx <= 8; idx++) {
        char role[16];
        (void)snprintf(role, sizeof role, "Role%u", idx);
        (void)snprintf(arg, sizeof arg, "\"name\":\"Role%u\",\"how\":\"per_person_night\"", idx);
        if (!done_tool(ADD, arg) || !fold_position((uint8_t)idx, role)) return false;
        (void)snprintf(arg, sizeof arg, "\"line\":\"Role%u\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":0", idx);
        if (!done_tool(RATE, arg)) return false;
    }
    return true;
}

static bool link_all_crew_positions(void) {
    char arg[128];
    for (uint32_t idx = 1; idx <= 8; idx++) {
        (void)snprintf(arg, sizeof arg, "\"line\":\"Role%u\",\"position\":\"Role%u\",\"from\":\"2027-01-01\"", idx, idx);
        if (!done_tool(POS, arg)) return false;
    }
    return true;
}

static void t_crew_seventy_two_entries_split_and_all_answer(ctest_t *test) {
    static const char *const keys[3] = {"crew-01", "crew-04", "crew-07"};
    char req[160];
    CHECK(test, seed_seventy_two_crew() && link_all_crew_positions());
    CHECK(test, has_gap("crew-01") && has_gap("crew-04") && has_gap("crew-07"));
    CHECK_EQ_U64(test, gap_out.count, 3);
    for (uint32_t idx = 0; idx < 3; idx++) {
        (void)snprintf(req, sizeof req, "\"month\":\"2027-01\",\"gap\":\"%s\",\"answers\":[{\"place\":1,\"number\":2}]",
                       keys[idx]);
        CHECK(test, done_ans(req));
        CHECK_EQ_U64(test, facts, 24);
        CHECK(test, !has_gap(keys[idx]));
        if (idx < 2) CHECK(test, has_gap(keys[idx + 1u]));
    }
    CHECK_EQ_U64(test, gap_out.count, 0);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 72);
}

static void t_line_thirty_nights_split_keeps_later_key(ctest_t *test) {
    static const char first_req[] = "\"month\":\"2027-01\",\"gap\":\"line-1\",\"usual\":true";
    static const char next_req[] = "\"month\":\"2027-01\",\"gap\":\"line-1-25\",\"usual\":true";
    char id[40];
    char day[16];
    CHECK(test, ask_money_bench_reset());
    for (uint32_t idx = 1; idx <= 30; idx++) {
        (void)snprintf(id, sizeof id, "22222222-2222-4222-8222-%012u", idx);
        (void)snprintf(day, sizeof day, "2027-01-%02u", idx);
        CHECK(test, ask_money_bench_event(id, day, 23, 6) && ask_money_bench_draft(id, "Night"));
    }
    CHECK(test, done(ADD, "\"name\":\"Cleaning\",\"how\":\"per_hour\"", 0));
    CHECK(test, done(RATE, "\"line\":\"Cleaning\",\"from\":\"2027-01-31\",\"amount\":10,\"vat\":0", 1));
    CHECK(test, done(CREW, "\"from\":\"2027-01-31\",\"lines\":[{\"line\":\"Cleaning\",\"number\":4}]", 2));
    CHECK(test, has_gap("line-1") && has_gap("line-1-25"));
    CHECK_EQ_U64(test, gap_out.count, 2);
    CHECK(test, done_ans(first_req));
    CHECK_EQ_U64(test, facts, 24);
    CHECK(test, !has_gap("line-1") && has_gap("line-1-25"));
    CHECK(test, done_ans(next_req));
    CHECK_EQ_U64(test, facts, 6);
    CHECK(test, !has_gap("line-1-25") && gap_out.count == 0);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 30);
}

static bool seed_mixed_vat_crew(bool second_rated) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(night_1, "2027-01-02", 23, 6) || !ask_money_bench_draft(night_1, "One")) return false;
    if (!done_tool(ADD, "\"name\":\"Bar\",\"how\":\"per_person_night\"")) return false;
    if (!done_tool(ADD, "\"name\":\"Door\",\"how\":\"per_person_night\"")) return false;
    if (!fold_position(1, "Bar") || !fold_position(2, "Door")) return false;
    if (!done_tool(POS, "\"line\":\"Bar\",\"position\":\"Bar\",\"from\":\"2027-01-01\"")) return false;
    if (!done_tool(POS, "\"line\":\"Door\",\"position\":\"Door\",\"from\":\"2027-01-01\"")) return false;
    if (!done_tool(RATE, "\"line\":\"Bar\",\"from\":\"2027-01-01\",\"amount\":50,\"vat\":20")) return false;
    return !second_rated || done_tool(RATE, "\"line\":\"Door\",\"from\":\"2027-01-01\",\"amount\":40,\"vat\":0");
}

static void t_crew_vat_shared_and_known_vat_refused_when_different(ctest_t *test) {
    static const char crew_vat9[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"vat\":9,\"answers\":[{\"place\":1,\"number\":2}]";
    static const char line_wrong[] =
        "\"month\":\"2027-01\",\"gap\":\"line-1\",\"vat\":9,\"usual\":true";
    CHECK(test, seed_mixed_vat_crew(false) && has_gap("crew-02"));
    CHECK(test, !gap_out.gap[0].vat_known && done_ans(crew_vat9));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900);
    CHECK(test, seed_mixed_vat_crew(true) && has_gap("crew-02"));
    CHECK(test, gap_out.gap[0].vat_known);
    CHECK(test, answers(ANS, crew_vat9, MONEY_OUTCOME_REFUSED, "already known as 20.00 %"));
    CHECK(test, setup_month() && has_gap("line-1"));
    CHECK(test, answers(ANS, line_wrong, MONEY_OUTCOME_REFUSED, "already known as 0.00 %"));
}

static void t_row_vat_applies_per_line_and_refusals_name_line(ctest_t *test) {
    static const char row_ok[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2},{\"place\":2,\"number\":0,\"vat\":9}]";
    static const char row_override[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"vat\":20,\"answers\":[{\"place\":1,\"number\":2},{\"place\":2,\"number\":0,\"vat\":9}]";
    static const char row_differs[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2,\"vat\":9},{\"place\":2,\"number\":0,\"vat\":9}]";
    static const char row_missing[] =
        "\"month\":\"2027-01\",\"gap\":\"crew-02\",\"answers\":[{\"place\":1,\"number\":2}]";
    CHECK(test, seed_mixed_vat_crew(false) && has_gap("crew-02") && !gap_out.gap[0].vat_known);
    CHECK(test, answers(ANS, row_differs, MONEY_OUTCOME_REFUSED, "(\"Bar\"): vat is already known as 20.00 %"));
    CHECK(test, answers(ANS, row_missing, MONEY_OUTCOME_REFUSED, "(\"Door\"): vat is not known for this line"));
    CHECK(test, done_ans(row_ok));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900);
    CHECK(test, seed_mixed_vat_crew(false) && has_gap("crew-02") && done_ans(row_override));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900);
}

static bool has_gap_in(const char *first_day, const char *key) {
    costs_month_input in = {.book = ask_money_bench_costs(), .venue = ask_money_bench_venue(), .sales = &empty_sales,
                            .first = ask_money_bench_night(first_day),
                            .tonight = eutime_night(call_time_us / 1000000, MONEY_VENUE_UTC_OFFSET_S)};
    costs_gaps_find(&in, &gap_scratch, &gap_out);
    return costs_gaps_named(&gap_out, core_str_from_cstr(key)) != NULL;
}

static void t_bill_and_line_accept_row_vat(ctest_t *test) {
    static const char bill_row[] =
        "\"month\":\"2027-02\",\"gap\":\"bill-1\",\"answers\":[{\"place\":1,\"amount\":120,\"vat\":9}]";
    static const char line_row[] =
        "\"month\":\"2027-01\",\"gap\":\"line-1\",\"answers\":[{\"place\":1,\"amount\":55,\"vat\":9}]";
    CHECK(test, ask_money_bench_reset());
    CHECK(test, done_tool(ADD, "\"name\":\"Gas\",\"how\":\"per_month\""));
    CHECK(test, has_gap_in("2027-02-01", "bill-1") && !gap_out.gap[0].vat_known && done_ans(bill_row));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 900);
    CHECK(test, setup_month() && has_gap("line-1"));
    CHECK(test, answers(ANS, line_row, MONEY_OUTCOME_REFUSED, "(\"Cleaning\"): vat is already known as 0.00 %"));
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
