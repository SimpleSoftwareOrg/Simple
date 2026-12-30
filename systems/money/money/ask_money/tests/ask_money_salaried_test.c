#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_COST_LINE,
    POSITION = MONEY_TOOL_SET_COST_POSITION,
    RATE = MONEY_TOOL_SET_COST_RATE,
    CREW = MONEY_TOOL_SET_USUAL_CREW,
    LIST = MONEY_TOOL_LIST_COSTS,
    MONTHLY = MONEY_TOOL_SET_SALARIED_PERSON,
    ARGUMENTS_MAX = 600,
    ROW_BYTES = 128,
    SPOT = 3
};

static const int64_t call_time_us = 1796227200000000;
static const char *const first_night = "11111111-1111-4111-8111-111111111111";
static const char *const second_night = "22222222-2222-4222-8222-222222222222";

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static uint8_t outcome;

static void keep(const unsigned char *payload, uint32_t bytes) {
    money_answered_money answered;
    uint32_t length = bytes - (uint32_t)sizeof answered;
    memcpy(&answered, payload, sizeof answered);
    outcome = answered.outcome;
    if (length > ASK_MONEY_TEXT_BYTES) length = 0;
    memcpy(said, payload + sizeof answered, length);
    said[length] = 0;
}

static bool call(uint16_t tool, const char *arguments) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    said[0] = 0;
    outcome = 0;
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    if (ask_money_bench_step(tool, whole, call_time_us) != EVTEST_OK || ask_money_bench_outputs() == 0) return false;
    if (!ask_money_bench_output_payload(ask_money_bench_outputs() - 1u, &payload, &bytes)) return false;
    keep(payload, bytes);
    return true;
}

static bool answers(uint16_t tool, const char *arguments, uint8_t wanted, const char *words) {
    return call(tool, arguments) && outcome == wanted && strstr(said, words) != NULL;
}

static bool done(uint16_t tool, const char *arguments, uint32_t seen) {
    static char yes[ARGUMENTS_MAX];
    (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%u", arguments, seen);
    return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone.");
}

static bool person(uint32_t number, const char *name) {
    unsigned char bytes[ROW_BYTES] = {0};
    const char *email = number == BENCH_OWNER ? "owner@example.org" : "";
    people_added added = {.person = number, .name_bytes = (uint16_t)strlen(name), .email_bytes = (uint16_t)strlen(email)};
    size_t used = sizeof added + strlen(name);
    memcpy(bytes, &added, sizeof added);
    memcpy(bytes + sizeof added, name, strlen(name));
    memcpy(bytes + used, email, strlen(email));
    return ask_money_bench_fold(MONEY_FOREIGN_PEOPLE_ADDED, bytes, (uint32_t)(used + strlen(email)), true) == EVTEST_OK;
}

static bool series_of(const char *uuid, uint8_t digit) {
    calendar_put_event_series link;
    memset(&link, 0, sizeof link);
    if (!bench_identity(uuid, link.event_id)) return false;
    memset(link.series_id, digit, sizeof link.series_id);
    return ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK;
}

static bool shift_of(const char *uuid, uint32_t number) {
    staff_shift_row row = {.position = SPOT, .slot = 1, .person = number, .pay_cents = 4000};
    if (!bench_identity(uuid, row.event)) return false;
    return ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row, true) == EVTEST_OK;
}

static bool position_named(void) {
    staff_position fact = {.position = SPOT, .pay_cents = 4000};
    memcpy(fact.name, "lamp", 4);
    return ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact, true) == EVTEST_OK;
}

static bool people_and_nights(void) {
    if (!ask_money_bench_reset() || !person(1, "Alex Example") || !person(2, "Bo Sample") || !person(3, "Bo Sample")) return false;
    if (!ask_money_bench_event(first_night, "2026-11-06", 23, 6)) return false;
    return ask_money_bench_event(second_night, "2026-11-13", 23, 6);
}

static bool two_series(void) {
    if (!ask_money_bench_draft(first_night, "Gala") || !ask_money_bench_draft(second_night, "Gala")) return false;
    return series_of(first_night, 0xab) && series_of(second_night, 0xcd);
}

static bool a_venue(void) {
    if (!people_and_nights() || !two_series() || !position_named()) return false;
    if (!shift_of(first_night, 1) || !shift_of(second_night, 2)) return false;
    ask_money_bench_took("2026-11-06");
    ask_money_bench_took("2026-11-13");
    return true;
}

static const char lamp_crew[] = "\"name\":\"Lamp crew\",\"how\":\"per_person_night\"";
static const char at_lamp[] = "\"line\":\"Lamp crew\",\"position\":\"lamp\",\"from\":\"2026-11-01\"";
static const char alex_monthly[] = "\"person\":\"alex example\",\"from\":\"2026-11-01\",\"monthly\":true";
static const char lamp_rate[] = "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":7,\"vat\":0";

static bool a_lamp_line(void) {
    return a_venue() && done(ADD, lamp_crew, 0) && done(POSITION, at_lamp, 1);
}

static void t_a_person_is_looked_at_then_entered(ctest_t *test) {
    CHECK(test, a_lamp_line());
    CHECK(test, answers(MONTHLY, alex_monthly, MONEY_OUTCOME_READ, "Nothing is changed yet."));
    CHECK(test, strstr(said, "a monthly pay covers the shifts of Alex Example (number 1).") != NULL);
    CHECK(test, strstr(said, "No monthly pay is entered") != NULL);
    CHECK(test, strstr(said, "The figure changes on 1 nights with income.") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_salaried, 0);
    CHECK(test, done(MONTHLY, alex_monthly, 0));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_salaried, 1);
    CHECK(test, answers(MONTHLY, alex_monthly, MONEY_OUTCOME_UNCHANGED, "Unchanged"));
    CHECK(test, answers(LIST, "", MONEY_OUTCOME_READ, "Alex Example: on a monthly pay from 2026-11-01 (change 3)."));
}

static void t_a_person_is_refused_in_words(ctest_t *test) {
    CHECK(test, a_lamp_line() && done(MONTHLY, alex_monthly, 0));
    CHECK(test, answers(MONTHLY, "\"person\":\"Cy\",\"from\":\"2026-11-01\",\"monthly\":true", MONEY_OUTCOME_REFUSED, "nobody called"));
    CHECK(test, answers(MONTHLY, "\"person\":\"Bo Sample\",\"from\":\"2026-11-01\",\"monthly\":true", MONEY_OUTCOME_REFUSED,
                        "Bo Sample (number 2), Bo Sample (number 3). Give the number"));
    CHECK(test, answers(MONTHLY, "\"person\":\"2\",\"from\":\"2026-11-01\",\"monthly\":true", MONEY_OUTCOME_READ, "(number 2)"));
    CHECK(test, answers(MONTHLY, "\"person\":\"1\",\"from\":\"2026-12-01\",\"monthly\":false,\"confirm\":true,\"seen\":0",
                        MONEY_OUTCOME_REFUSED, "who is on a monthly pay was set"));
    CHECK(test, answers(MONTHLY, "\"person\":\"1\",\"from\":\"2026-12-01\",\"monthly\":true,\"replaces\":2",
                        MONEY_OUTCOME_REFUSED, "no change of this person"));
    CHECK(test, answers(MONTHLY, "\"person\":\"1\",\"from\":\"2026-12-01\"", MONEY_OUTCOME_BAD_ARGUMENTS, "monthly: required"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_salaried, 1);
}

static void t_a_usual_crew_is_named_to_be_looked_at(ctest_t *test) {
    CHECK(test, a_lamp_line());
    CHECK(test, answers(CREW, "\"lines\":[{\"line\":\"Lamp crew\",\"number\":2}],\"from\":\"2026-11-01\"", MONEY_OUTCOME_READ,
                        "without people on a monthly pay"));
    CHECK(test, done(CREW, "\"lines\":[{\"line\":\"Lamp crew\",\"number\":2}],\"from\":\"2026-11-01\"", 2));
    CHECK(test, answers(MONTHLY, alex_monthly, MONEY_OUTCOME_READ, "Look at the usual crew of: Lamp crew"));
}

static void t_two_series_with_one_name_go_by_their_digits(ctest_t *test) {
    CHECK(test, a_lamp_line());
    CHECK(test, answers(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":7,\"vat\":0" ",\"kind\":\"Gala\"",
                                MONEY_OUTCOME_REFUSED, "abababab, newest event 2026-11-06"));
    CHECK(test, strstr(said, "cdcdcdcd, newest event 2026-11-13") != NULL);
    CHECK(test, done(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":7,\"vat\":0" ",\"kind\":\"ABABABAB\"", 2));
    CHECK(test, done(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":7,\"vat\":0" ",\"kind\":\"cdcdcdcd\"", 3));
    CHECK_EQ_U64(test, ask_money_bench_costs()->rate[0].said.series[0], 0xab);
    CHECK_EQ_U64(test, ask_money_bench_costs()->rate[1].said.series[0], 0xcd);
    CHECK(test, answers(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":7,\"vat\":0" ",\"kind\":\"01234567\"",
                                MONEY_OUTCOME_REFUSED, "no event of a series"));
}

static void t_a_rate_without_paid_says_so(ctest_t *test) {
    CHECK(test, a_lamp_line());
    CHECK(test, answers(RATE, lamp_rate, MONEY_OUTCOME_READ, "how it is paid: not known"));
    CHECK(test, done(RATE, lamp_rate, 2));
    CHECK(test, answers(LIST, "", MONEY_OUTCOME_READ, "how it is paid: not known"));
}

CTEST_SUITE("ask_money_salaried", {"looked_at_then_entered", t_a_person_is_looked_at_then_entered},
            {"refused_in_words", t_a_person_is_refused_in_words}, {"usual_crew_named", t_a_usual_crew_is_named_to_be_looked_at},
            {"one_name_two_series", t_two_series_with_one_name_go_by_their_digits},
            {"paid_not_known", t_a_rate_without_paid_says_so})
