#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { GET = MONEY_TOOL_GET_NIGHT_INCOME, LIST = MONEY_TOOL_LIST_INCOME, FORECAST = MONEY_TOOL_SET_NIGHT_FORECAST,
       INCOME = MONEY_TOOL_SET_NIGHT_INCOME };

enum { STAFF = 2, GONE_OWNER = 3, UNKNOWN = 99, RECORD_BYTES = 256 };

static const char owners_only[] = "Refused: only an owner signed in as a person can change this.";
static const char costs_only[] =
    "Refused: only owners signed in as a person can see or change costs; nothing was changed.";
static const char forecast[] = "{\"date\":\"2026-12-12\",\"expected\":1234.5}";
static const char income[] = "{\"date\":\"2026-03-14\",\"bar\":700,\"door\":280}";

typedef struct asker {
    uint32_t person;
    uint8_t caller;
} asker;

static const asker turned_away[] = {
    {STAFF, CALL_CALLER_PERSON},         {GONE_OWNER, CALL_CALLER_PERSON}, {UNKNOWN, CALL_CALLER_PERSON},
    {0, CALL_CALLER_PERSON},             {BENCH_OWNER, CALL_CALLER_READER}, {STAFF, CALL_CALLER_READER},
    {BENCH_OWNER, CALL_CALLER_LOGGED},   {STAFF, CALL_CALLER_LOGGED}};

static bool person_added(uint32_t person, const char *email) {
    unsigned char record[RECORD_BYTES] = {0};
    people_added fact = {.person = person, .name_bytes = 1, .email_bytes = (uint16_t)strlen(email)};
    memcpy(record, &fact, sizeof fact);
    record[sizeof fact] = 'n';
    memcpy(record + sizeof fact + 1u, email, fact.email_bytes);
    return ask_money_bench_fold(MONEY_FOREIGN_PEOPLE_ADDED, record, (uint32_t)(sizeof fact + 1u + fact.email_bytes),
                                false) == EVTEST_OK;
}

static bool venue(void) {
    people_removed gone = {.person = GONE_OWNER};
    if (!ask_money_bench_reset() || !person_added(STAFF, "staff@example.org")) return false;
    if (!person_added(GONE_OWNER, "OWNER@example.org")) return false;
    return ask_money_bench_fold(MONEY_FOREIGN_PEOPLE_REMOVED, &gone, sizeof gone, false) == EVTEST_OK;
}

static bool asked(asker who, uint16_t tool, const char *arguments) {
    call_request call = ask_money_bench_call(tool, (uint32_t)strlen(arguments));
    call.ticket.person = who.person;
    call.ticket.caller = who.caller;
    return ask_money_bench_send(&call, arguments, call.args_bytes, false) == EVTEST_OK && ask_money_bench_outputs() == 1u;
}

static bool answered(money_answered_money *fixed, const char *text) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    size_t length = strlen(text);
    if (ask_money_bench_output_kind(0) != MONEY_ANSWERED_MONEY || !ask_money_bench_output_payload(0, &payload, &bytes)) return false;
    if (bytes != sizeof *fixed + length) return false;
    memcpy(fixed, payload, sizeof *fixed);
    return memcmp(payload + sizeof *fixed, text, length) == 0;
}

static bool refused(asker who, uint16_t tool, const char *arguments) {
    money_answered_money fixed;
    return asked(who, tool, arguments) && answered(&fixed, owners_only) && fixed.outcome == MONEY_OUTCOME_BAD_ARGUMENTS &&
           fixed.night == 0 && fixed.first_night == 0 && fixed.last_night == 0;
}

static void t_an_owner_in_person_writes(ctest_t *test) {
    asker owner = {BENCH_OWNER, CALL_CALLER_PERSON};
    CHECK(test, venue());
    CHECK(test, asked(owner, FORECAST, forecast));
    CHECK_EQ_U64(test, ask_money_bench_output_kind(0), MONEY_FORECAST_PUT);
    CHECK(test, asked(owner, INCOME, income));
    CHECK_EQ_U64(test, ask_money_bench_output_kind(0), MONEY_SALES_PUT_NIGHT_INCOME);
}

static void t_nobody_else_writes(ctest_t *test) {
    CHECK(test, venue());
    for (size_t index = 0; index < sizeof turned_away / sizeof turned_away[0]; index++) {
        CHECK(test, refused(turned_away[index], FORECAST, forecast));
        CHECK(test, refused(turned_away[index], INCOME, income));
    }
}

static void t_the_refusal_comes_before_the_arguments(ctest_t *test) {
    asker staff = {STAFF, CALL_CALLER_PERSON};
    CHECK(test, venue());
    CHECK(test, refused(staff, FORECAST, "{\"nonsense\":1}"));
    CHECK(test, refused(staff, INCOME, "{}"));
    CHECK(test, refused(staff, INCOME, "not json"));
}

static bool costs_refused(asker who, uint16_t tool) {
    money_answered_money fixed;
    return asked(who, tool, "not json") && answered(&fixed, costs_only) && fixed.outcome == MONEY_OUTCOME_BAD_ARGUMENTS;
}

static void t_the_cost_tools_are_for_owners_in_person(ctest_t *test) {
    money_answered_money fixed;
    asker owner = {BENCH_OWNER, CALL_CALLER_PERSON};
    CHECK(test, venue());
    for (uint16_t tool = MONEY_TOOL_ADD_COST_LINE; tool <= MONEY_TOOL_ANSWER_COST_GAP; tool++) {
        for (size_t index = 0; index < sizeof turned_away / sizeof turned_away[0]; index++) {
            CHECK(test, costs_refused(turned_away[index], tool));
        }
        CHECK(test, asked(owner, tool, "{}"));
        CHECK(test, !answered(&fixed, costs_only));
    }
}

static bool open_to_staff(uint16_t tool) {
    asker staff = {STAFF, CALL_CALLER_PERSON};
    money_answered_money fixed;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    const char *arguments = tool == LIST ? "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-12\"}" : "{\"date\":\"2026-12-12\"}";
    if (!asked(staff, tool, arguments)) return false;
    if (ask_money_bench_output_kind(0) != MONEY_ANSWERED_MONEY || !ask_money_bench_output_payload(0, &payload, &bytes)) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.outcome == MONEY_OUTCOME_READ;
}

static void t_only_the_two_income_reads_are_open(ctest_t *test) {
    CHECK(test, venue());
    for (uint16_t tool = 0; tool < 64; tool++) {
        if (tool >= MONEY_TOOLS_OF_MONEY && tool < MONEY_CASH_TOOLS_END) continue;
        CHECK(test, open_to_staff(tool) == (tool == GET || tool == LIST));
    }
}

static bool reads_as_the_owner_does(asker who, uint16_t tool, const char *arguments) {
    money_answered_money owners;
    money_answered_money theirs;
    asker owner = {BENCH_OWNER, CALL_CALLER_PERSON};
    if (!asked(owner, tool, arguments) || !answered(&owners, "")) return false;
    if (!asked(who, tool, arguments) || !answered(&theirs, "")) return false;
    owners.call.ticket = theirs.call.ticket;
    return theirs.outcome == MONEY_OUTCOME_READ && memcmp(&owners, &theirs, sizeof owners) == 0;
}

static void t_reading_is_as_it_was(ctest_t *test) {
    CHECK(test, venue());
    for (size_t index = 0; index < sizeof turned_away / sizeof turned_away[0]; index++) {
        CHECK(test, reads_as_the_owner_does(turned_away[index], GET, "{\"date\":\"2026-12-12\"}"));
        CHECK(test, reads_as_the_owner_does(turned_away[index], LIST,
                                            "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-12\"}"));
    }
}

CTEST_SUITE("ask_money_owners",
            {"an_owner_in_person_writes", t_an_owner_in_person_writes},
            {"nobody_else_writes", t_nobody_else_writes},
            {"the_refusal_comes_before_the_arguments", t_the_refusal_comes_before_the_arguments},
            {"reading_is_as_it_was", t_reading_is_as_it_was},
            {"the_cost_tools_are_for_owners_in_person", t_the_cost_tools_are_for_owners_in_person},
            {"only_the_two_income_reads_are_open", t_only_the_two_income_reads_are_open})
