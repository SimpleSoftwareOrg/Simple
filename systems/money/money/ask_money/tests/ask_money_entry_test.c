#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_COST_LINE,
    RATE = MONEY_TOOL_SET_COST_RATE,
    COST = MONEY_TOOL_SET_COST,
    ARGUMENTS_MAX = 600
};

static const int64_t call_time_us = 1796227200000000;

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

static bool answers(uint16_t tool, const char *arguments, uint8_t wanted, const char *words) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    said[0] = 0;
    outcome = 0;
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    if (ask_money_bench_step(tool, whole, call_time_us) != EVTEST_OK || ask_money_bench_outputs() == 0) return false;
    if (!bench_output_payload(ask_money_bench_outputs() - 1u, &payload, &bytes)) return false;
    keep(payload, bytes);
    if (ask_money_bench_outputs() != (outcome == MONEY_OUTCOME_CHANGED ? 2u : 1u)) return false;
    return outcome == wanted && strstr(said, words) != NULL;
}

static bool looks(const char *arguments, const char *words) {
    return answers(COST, arguments, MONEY_OUTCOME_READ, words);
}

static bool refuses(const char *arguments, const char *words) {
    return answers(COST, arguments, MONEY_OUTCOME_REFUSED, words);
}

static bool wrong(const char *arguments, const char *words) {
    return answers(COST, arguments, MONEY_OUTCOME_BAD_ARGUMENTS, words);
}

static bool done(uint16_t tool, const char *arguments, uint32_t seen) {
    static char yes[ARGUMENTS_MAX];
    (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%u", arguments, seen);
    return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

static bool nights(void) {
    static const char *const first = "11111111-1111-4111-8111-111111111111";
    static const char *const second = "22222222-2222-4222-8222-222222222222";
    static const char *const third = "33333333-3333-4333-8333-333333333333";
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(first, "2026-11-06", 23, 6) || !ask_money_bench_draft(first, "Gala")) return false;
    if (!ask_money_bench_event(second, "2026-11-20", 20, 3) || !ask_money_bench_draft(second, "Early")) return false;
    if (!ask_money_bench_event(third, "2026-11-20", 23, 6) || !ask_money_bench_draft(third, "Late")) return false;
    ask_money_bench_took("2026-11-06");
    return true;
}

static bool lines(void) {
    return nights() && done(ADD, "\"name\":\"DJ\",\"how\":\"per_night\"", 0) &&
           done(ADD, "\"name\":\"Rent\",\"how\":\"per_month\"", 1) &&
           done(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"", 2);
}

static const char dj_fee[] = "\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":150,\"vat\":0,\"paid\":\"cash\"";

static void t_an_entry_is_looked_at_then_written(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, looks(dj_fee, "Now: nothing."));
    CHECK(test, strstr(said, "With this: 150.00 EUR entered by an owner, VAT inside 0.00 %, paid in cash.") != NULL);
    CHECK(test, strstr(said, "change by +150.00 EUR without VAT.") != NULL);
    CHECK(test, strstr(said, "confirm true, seen 1 and amount 150.00.") != NULL);
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"number\":1,\"vat\":0,\"confirm\":true,\"seen\":1",
                        "there is no rate"));
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"vat\":0,\"amount\":150,\"confirm\":true",
                        "confirm needs seen"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_the_yes_writes_it_once(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, done(COST, dj_fee, 1));
    CHECK(test, strstr(said, "Done: it is entry 1.") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.fact, 1);
    CHECK_EQ_U64(test, ask_money_bench_costs()->last_fact, 3);
    CHECK(test, answers(COST, dj_fee, MONEY_OUTCOME_UNCHANGED, "Unchanged"));
    CHECK(test, looks("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":0,\"vat\":0",
                        "Now: 150.00 EUR entered by an owner (entry 1)."));
    CHECK(test, strstr(said, "0.00 means it cost nothing") != NULL);
}

static void t_two_yeses_with_one_seen_write_once(ctest_t *test) {
    CHECK(test, lines() && done(COST, dj_fee, 1));
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":175,\"vat\":0,\"confirm\":true,\"seen\":1",
                        "Meanwhile entry 1 is the newest entry of this line"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 1);
    CHECK(test, done(COST, "\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":175,\"vat\":0", 2));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.replaces, 1);
}

static void t_a_rate_between_the_look_and_the_yes(ctest_t *test) {
    CHECK(test, lines() && done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"amount\":40,\"vat\":0", 1));
    CHECK(test, looks("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0",
                        "With this: 80.00 EUR entered by an owner, for 2,"));
    CHECK(test, strstr(said, "Now: about 40.00 EUR from the rate.") != NULL);
    CHECK(test, done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"amount\":50,\"vat\":0", 4));
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0,\"amount\":80,\"confirm\":true,\"seen\":4",
                        "a rate was set"));
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0,\"confirm\":true,\"seen\":5",
                        "Send amount 100.00"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_a_move_then_a_take_back(ctest_t *test) {
    CHECK(test, lines() && done(COST, dj_fee, 1));
    CHECK(test, looks("\"line\":\"DJ\",\"date\":\"2026-11-13\",\"amount\":150,\"vat\":0,\"moved_from\":\"2026-11-06\"",
                      "entry 1 moves away from 2026-11-06; there it then says: nothing."));
    CHECK(test, strstr(said, "That night has neither an event nor sales") != NULL);
    CHECK(test, done(COST,
                        "\"line\":\"DJ\",\"date\":\"2026-11-13\",\"amount\":150,\"vat\":0,\"moved_from\":\"2026-11-06\"", 2));
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"take_back\":true", "nothing is entered"));
    CHECK(test, looks("\"line\":\"DJ\",\"date\":\"2026-11-13\",\"take_back\":true", "Take back entry 2 of \"DJ\""));
    CHECK(test, strstr(said, "Then: nothing.") != NULL);
    CHECK(test, done(COST, "\"line\":\"DJ\",\"date\":\"2026-11-13\",\"take_back\":true", 3));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.state, MONEY_COSTS_ENTRY_TAKEN_BACK);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.replaces, 2);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_refused, 0);
}

static void t_a_move_onto_a_taken_place_is_refused(ctest_t *test) {
    CHECK(test, lines() && done(COST, dj_fee, 1));
    CHECK(test, done(COST, "\"line\":\"DJ\",\"date\":\"2026-11-13\",\"amount\":10,\"vat\":0", 2));
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-13\",\"amount\":150,\"vat\":0,\"moved_from\":\"2026-11-06\"",
                        "another entry stands there already"));
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":1,\"vat\":0,\"moved_from\":\"2026-11-06\"",
                        "the same night"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 2);
}

static void t_the_event_is_found_or_asked(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"amount\":30,\"vat\":0", "event \"Gala\""));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"amount\":30,\"vat\":0",
                        "more than one event fits"));
    CHECK(test, strstr(said, "33333333 Late") != NULL);
    CHECK(test, done(COST,
                        "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"late\",\"amount\":30,\"vat\":0", 3));
    CHECK(test, done(COST,
                        "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"22222222\",\"amount\":20,\"vat\":0", 4));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"take_back\":true", "more than one event fits"));
    CHECK(test, done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"Late\",\"take_back\":true", 5));
}

static void t_a_wrong_event_is_said(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-27\",\"amount\":30,\"vat\":0", "no such event"));
    CHECK(test, refuses("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"event\":\"Gala\",\"amount\":30,\"vat\":0",
                        "only for a line per person and event"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_refused, 0);
}

static void t_a_month_and_a_further_part(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, wrong("\"line\":\"Rent\",\"date\":\"2026-11-01\",\"amount\":900,\"vat\":0", "give month, not date"));
    CHECK(test, done(COST, "\"line\":\"Rent\",\"month\":\"2026-11\",\"amount\":900,\"vat\":0", 2));
    CHECK(test, looks("\"line\":\"Rent\",\"month\":\"2026-11\",\"amount\":950,\"vat\":0",
                      "Now: 900.00 EUR entered by an owner (entry 1)."));
    CHECK(test, done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"amount\":40,\"vat\":0", 1));
    CHECK(test, looks("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"part\":1,\"amount\":60,\"vat\":20",
                        "Is that all for this line? Then enter 0"));
    CHECK(test, strstr(said, ", part 1.") != NULL);
}

static void t_wrong_arguments_are_said(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, wrong("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":1", "vat: required"));
    CHECK(test, wrong("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"vat\":0", "give amount, or number"));
    CHECK(test, wrong("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"number\":1.1,\"vat\":0", "whole quarters"));
    CHECK(test, wrong("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":1,\"vat\":0,\"paid\":\"card\"",
                        "cash or bank"));
    CHECK(test, wrong("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":1,\"vat\":0,\"part\":256",
                        "part: a whole number"));
    CHECK(test, wrong("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"take_back\":true,\"amount\":1",
                        "take_back: name only"));
}

static void t_a_wrong_day_line_or_sum_is_said(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, wrong("\"line\":\"DJ\",\"date\":\"1999-01-01\",\"amount\":1,\"vat\":0", "between 2000-01-01"));
    CHECK(test, wrong("\"line\":\"DJ\",\"amount\":1,\"vat\":0", "date: required"));
    CHECK(test, wrong("\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":10000000.01,\"vat\":0", "amount: euro"));
    CHECK(test, refuses("\"line\":\"Fog\",\"date\":\"2026-11-06\",\"amount\":1,\"vat\":0", "there is no cost line"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static bool rent_with_a_rate(void) {
    return lines() && done(RATE, "\"line\":\"Rent\",\"from\":\"2026-11-01\",\"amount\":900,\"vat\":0", 2);
}

static void t_a_month_speaks_of_the_month(ctest_t *test) {
    CHECK(test, rent_with_a_rate());
    CHECK(test, looks("\"line\":\"Rent\",\"month\":\"2026-11\",\"amount\":950,\"vat\":0",
                      " The costs of the month change by +50.00 EUR without VAT."));
    CHECK(test, looks("\"line\":\"Rent\",\"month\":\"2026-11\",\"part\":1,\"amount\":60,\"vat\":0",
                      "\nPart 0 of this line is then not known for this month. Is that all for this line? "
                      "Then enter 0 for the others."));
}

static void t_an_unknown_month_is_said(ctest_t *test) {
    CHECK(test, rent_with_a_rate());
    CHECK(test, done(COST, "\"line\":\"Rent\",\"month\":\"2026-11\",\"part\":1,\"amount\":60,\"vat\":0", 4));
    CHECK(test, looks("\"line\":\"Rent\",\"month\":\"2026-11\",\"amount\":950,\"vat\":0",
                      " The costs of the month were not known for this line."));
    CHECK(test, done(COST, "\"line\":\"Rent\",\"month\":\"2026-11\",\"amount\":950,\"vat\":0", 5));
    CHECK(test, looks("\"line\":\"Rent\",\"month\":\"2026-11\",\"take_back\":true",
                      " The costs of the month are then not known."));
}

static bool investments(void) {
    return lines() && done(ADD, "\"name\":\"Stage\",\"how\":\"per_night\",\"result\":\"investment\"", 3) &&
           done(ADD, "\"name\":\"Roof\",\"how\":\"per_month\",\"result\":\"investment\"", 4);
}

static const char night_left[] = " This is an investment: it does not change what is left of the night.";
static const char month_left[] = " This is an investment: it does not change what is left of the month.";

static void t_an_investment_changes_nothing_left(ctest_t *test) {
    CHECK(test, investments());
    CHECK(test, looks("\"line\":\"Stage\",\"date\":\"2026-11-06\",\"amount\":500,\"vat\":0", night_left));
    CHECK(test, strstr(said, "The costs of") == NULL);
    CHECK(test, looks("\"line\":\"Roof\",\"month\":\"2026-11\",\"amount\":500,\"vat\":0", month_left));
    CHECK(test, strstr(said, "The costs of") == NULL);
}

static void t_an_investment_moved_or_taken_back(ctest_t *test) {
    CHECK(test, investments());
    CHECK(test, done(COST, "\"line\":\"Stage\",\"date\":\"2026-11-06\",\"amount\":500,\"vat\":0", 4));
    CHECK(test, looks("\"line\":\"Stage\",\"date\":\"2026-11-13\",\"amount\":500,\"vat\":0,\"moved_from\":\"2026-11-06\"",
                      night_left));
    CHECK(test, strstr(said, "The costs of") == NULL);
    CHECK(test, looks("\"line\":\"Stage\",\"date\":\"2026-11-06\",\"take_back\":true", night_left));
    CHECK(test, strstr(said, "The costs of") == NULL);
}

static const char gala_first[] = "11111111-1111-4111-8111-111111111111";

static bool gala_moved_after_its_entry(void) {
    return lines() && done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"amount\":30,\"vat\":0", 3) &&
           ask_money_bench_event(gala_first, "2026-11-12", 23, 6);
}

static void t_an_entry_follows_its_moved_event(ctest_t *test) {
    CHECK(test, gala_moved_after_its_entry());
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"take_back\":true", "nothing is entered"));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"amount\":45,\"vat\":0", "no such event"));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-12\",\"take_back\":true",
                      "Take back entry 1 of \"Ushers\", 2026-11-12, event \"Gala\".\nNow: 30.00 EUR entered by an owner (entry 1)."
                      "\nThen: nothing. The costs of the night change by -30.00 EUR without VAT."));
    CHECK(test, done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-12\",\"take_back\":true", 4));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.state, MONEY_COSTS_ENTRY_TAKEN_BACK);
    CHECK(test, ask_money_bench_costs()->entry[1].said.day == ask_money_bench_costs()->entry[0].said.day);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_refused, 0);
}

static void t_a_moved_event_is_corrected_where_it_is(ctest_t *test) {
    CHECK(test, gala_moved_after_its_entry());
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-12\",\"amount\":45,\"vat\":0",
                      "\nNow: 30.00 EUR entered by an owner (entry 1)."));
    CHECK(test, strstr(said, "The costs of the night change by +15.00 EUR without VAT.") != NULL);
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"Late\",\"amount\":30,\"vat\":0,"
                        "\"moved_from\":\"2026-11-06\"", "nothing is entered"));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"Late\",\"amount\":30,\"vat\":0,"
                      "\"moved_from\":\"2026-11-12\"", "entry 1 moves away from 2026-11-12; there it then says: nothing."));
    CHECK(test, strstr(said, "The costs of the night change by -30.00 EUR without VAT.") != NULL);
    CHECK(test, done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-12\",\"amount\":45,\"vat\":0", 4));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.replaces, 1);
}

static void t_an_estimate_that_does_not_count_says_why(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, looks("\"line\":\"DJ\",\"date\":\"2026-11-13\",\"amount\":7.77,\"vat\":0,\"paid\":\"cash\",\"estimated\":true",
                      "With this: about 7.77 EUR entered by an owner, VAT inside 0.00 %, paid in cash, not counted on a night "
                      "that does not take place. The costs of the night change by 0.00 EUR without VAT."));
}

CTEST_SUITE("ask_money_entry", {"looked_at_then_written", t_an_entry_is_looked_at_then_written},
            {"the_yes_writes_once", t_the_yes_writes_it_once},
            {"two_yeses_one_seen", t_two_yeses_with_one_seen_write_once},
            {"a_rate_between", t_a_rate_between_the_look_and_the_yes},
            {"move_then_take_back", t_a_move_then_a_take_back},
            {"move_onto_taken", t_a_move_onto_a_taken_place_is_refused},
            {"event_found_or_asked", t_the_event_is_found_or_asked},
            {"wrong_event", t_a_wrong_event_is_said},
            {"month_and_part", t_a_month_and_a_further_part},
            {"wrong_arguments", t_wrong_arguments_are_said},
            {"wrong_day_line_sum", t_a_wrong_day_line_or_sum_is_said},
            {"month_words", t_a_month_speaks_of_the_month}, {"unknown_month", t_an_unknown_month_is_said},
            {"follows_a_moved_event", t_an_entry_follows_its_moved_event},
            {"moved_event_corrected", t_a_moved_event_is_corrected_where_it_is},
            {"estimate_not_counted", t_an_estimate_that_does_not_count_says_why},
            {"investment_words", t_an_investment_changes_nothing_left},
            {"investment_moved_or_back", t_an_investment_moved_or_taken_back})
