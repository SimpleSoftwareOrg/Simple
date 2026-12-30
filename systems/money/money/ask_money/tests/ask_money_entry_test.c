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
                        "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"33333333\",\"amount\":30,\"vat\":0", 3));
    CHECK(test, done(COST,
                        "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"22222222\",\"amount\":20,\"vat\":0", 4));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"take_back\":true", "more than one event fits"));
    CHECK(test, done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"33333333\",\"take_back\":true", 5));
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
static const char late_third[] = "33333333-3333-4333-8333-333333333333";
static const char gala_fee[] = "\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"11111111\",\"amount\":30,\"vat\":0";
static const char late_fee[] = "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"33333333\",\"amount\":20,\"vat\":0";

static bool gala_moved_after_its_entry(void) {
    return lines() && done(COST, gala_fee, 3) &&
           ask_money_bench_event(gala_first, "2026-11-12", 23, 6);
}

static void t_an_entry_follows_its_moved_event(ctest_t *test) {
    CHECK(test, gala_moved_after_its_entry());
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"take_back\":true", "nothing is entered"));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"amount\":45,\"vat\":0", "no such event"));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-12\",\"take_back\":true",
                      "Take back entry 1 of \"Ushers\", 2026-11-12, event \"Gala\".\nNow: 30.00 EUR entered by an owner (entry 1)."
                      "\nThen: nothing. The costs of the night change by -30.00 EUR without VAT."));
    CHECK(test, done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-12\",\"event\":\"11111111\",\"take_back\":true", 4));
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
    CHECK(test, done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-12\",\"event\":\"11111111\",\"amount\":45,\"vat\":0", 4));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.replaces, 1);
}

static void t_an_estimate_that_does_not_count_says_why(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, looks("\"line\":\"DJ\",\"date\":\"2026-11-13\",\"amount\":7.77,\"vat\":0,\"paid\":\"cash\",\"estimated\":true",
                      "With this: about 7.77 EUR entered by an owner, VAT inside 0.00 %, paid in cash, not counted on a night "
                      "that does not take place. The costs of the night change by 0.00 EUR without VAT."));
}

static const char sixth_back[] = "\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"take_back\":true";
static const char sixth_fee[] = "\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"amount\":45,\"vat\":0";
static const char sixth_to_early[] = "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"Early\",\"amount\":30,\"vat\":0,"
                                     "\"moved_from\":\"2026-11-06\"";
static char yes_told[ARGUMENTS_MAX];

static size_t put_told(size_t used, const char *told, const char *name) {
    const char *found = strstr(told, name);
    if (found == NULL) return used;
    return used + (size_t)snprintf(yes_told + used, sizeof yes_told - used, ",\"%.*s\":\"%.8s\"", (int)strlen(name) - 2,
                                   name + 1, found + strlen(name));
}

static bool told(const char *arguments) {
    const char *words = NULL;
    const char *seen = NULL;
    size_t used = 0;
    if (!looks(arguments, "call again with confirm true, event ")) return false;
    words = strstr(said, "confirm true,");
    seen = strstr(words, " seen ");
    if (seen == NULL) return false;
    used = (size_t)snprintf(yes_told, sizeof yes_told, "%s", arguments);
    if (strstr(arguments, "\"event\"") == NULL) used = put_told(used, words, " event ");
    used = put_told(used, words, " moved_event ");
    (void)snprintf(yes_told + used, sizeof yes_told - used, ",\"confirm\":true,\"seen\":%.1s", seen + strlen(" seen "));
    return true;
}

static bool yes_as_told(void) {
    return answers(COST, yes_told, MONEY_OUTCOME_CHANGED, "\nDone");
}

static bool two_fees(void) {
    return lines() && done(COST, gala_fee, 3) && done(COST, late_fee, 4);
}

static bool gala_and_late_swap(void) {
    return ask_money_bench_event(gala_first, "2026-11-20", 23, 6) && ask_money_bench_event(late_third, "2026-11-06", 23, 6);
}

static void t_a_yes_as_the_look_words_it_is_taken(ctest_t *test) {
    CHECK(test, lines());
    CHECK(test, told(sixth_fee));
    CHECK(test, strstr(said, "confirm true, event 11111111, seen 3 and amount 45.00.") != NULL);
    CHECK(test, yes_as_told());
    CHECK(test, told("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"11111111\",\"amount\":50,\"vat\":0") && yes_as_told());
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.replaces, 1);
    CHECK(test, told(sixth_back));
    CHECK(test, strstr(said, "confirm true, event 11111111, seen 5.") != NULL);
    CHECK(test, yes_as_told());
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.replaces, 2);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_refused, 0);
}

static void t_a_swap_before_the_yes_takes_nothing_back(ctest_t *test) {
    CHECK(test, two_fees() && told(sixth_back) && gala_and_late_swap());
    CHECK(test, refuses(yes_told, "nothing is entered for this line, night and part. Nothing changed. "
                                  "On 2026-11-06 there is now:\n33333333 Late"));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"take_back\":true,\"confirm\":true,\"seen\":5",
                        "confirm needs event, the 8 digits the look before gave. There is now:\n33333333 Late\n"
                        "Look again without confirm. Nothing changed."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 2);
    CHECK(test, told(sixth_back) && yes_as_told());
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.replaces, 2);
}

static void t_a_swap_before_the_yes_enters_nothing(ctest_t *test) {
    CHECK(test, lines() && told(sixth_fee) && gala_and_late_swap());
    CHECK(test, refuses(yes_told, "has no such event. Nothing changed. On 2026-11-06 there is now:\n33333333 Late"));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"amount\":45,\"vat\":0,\"confirm\":true,\"seen\":3",
                        "confirm needs event"));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"Late\",\"amount\":45,\"vat\":0,"
                        "\"confirm\":true,\"seen\":3", "confirm needs event"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_a_swap_before_the_yes_corrects_nothing(ctest_t *test) {
    CHECK(test, two_fees() && told(sixth_fee));
    CHECK(test, strstr(said, "Now: 30.00 EUR entered by an owner (entry 1).") != NULL);
    CHECK(test, gala_and_late_swap() && refuses(yes_told, "On 2026-11-06 there is now:\n33333333 Late"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 2);
}

static void t_an_event_gone_before_the_yes_is_said(ctest_t *test) {
    CHECK(test, two_fees() && told(sixth_back) && ask_money_bench_event(gala_first, "2026-11-12", 23, 6));
    CHECK(test, refuses(yes_told, "Nothing changed. On 2026-11-06 there is no event now."));
    CHECK(test, lines() && told(sixth_fee));
    CHECK(test, ask_money_bench_event(gala_first, "2026-11-12", 23, 6));
    CHECK(test, refuses(yes_told, "Nothing changed. On 2026-11-06 there is no event now."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_a_move_names_the_event_it_leaves(ctest_t *test) {
    static const char digits_missing[] = "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"22222222\",\"amount\":30,"
                                         "\"vat\":0,\"moved_from\":\"2026-11-06\",\"confirm\":true,\"seen\":5";
    CHECK(test, two_fees());
    CHECK(test, looks(sixth_to_early, "confirm true, event 22222222, moved_event 11111111, seen 5 and amount 30.00."));
    CHECK(test, refuses(digits_missing, "confirm needs moved_event, the 8 digits the look before gave. There is now:\n11111111 Gala"));
    CHECK(test, gala_and_late_swap());
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"22222222\",\"amount\":30,\"vat\":0,"
                        "\"moved_from\":\"2026-11-06\",\"moved_event\":\"11111111\",\"confirm\":true,\"seen\":5",
                        "On 2026-11-06 there is now:\n33333333 Late"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 2);
    CHECK(test, done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"event\":\"22222222\",\"amount\":30,\"vat\":0,"
                           "\"moved_from\":\"2026-11-06\",\"moved_event\":\"33333333\"", 5));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.replaces, 2);
    CHECK(test, wrong("\"line\":\"Ushers\",\"date\":\"2026-11-20\",\"amount\":1,\"vat\":0,\"moved_event\":\"33333333\"",
                      "only with moved_from"));
}

static const char dj_number[] = "\"line\":\"DJ\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0";
static const char ninth[] = "55555555-5555-4555-8555-555555555555";
static const char many_events[] = "more events than are looked at for a rate. Give amount. Nothing changed.";

static const char *crowd(char last) {
    static char uuid[] = "44444440-4444-4444-8444-444444444444";
    uuid[7] = last;
    return uuid;
}

static bool other_event(const char *uuid, uint8_t brand, uint8_t status) {
    int64_t start = ask_money_bench_local("2026-11-06", 20, 0);
    calendar_event_set core = {.brand = brand, .status = status, .kind = 1, .start_utc = start, .end_utc = start + BENCH_HOUR_S};
    return bench_identity(uuid, core.event_id) && ask_money_bench_core(&core);
}

static bool eight_events(void) {
    bool held = lines() && done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"amount\":40,\"vat\":0", 1) &&
                done(RATE, "\"line\":\"Ushers\",\"from\":\"2026-11-01\",\"amount\":40,\"vat\":0", 3);
    for (char last = '1'; last <= '7'; last++) held = held && other_event(crowd(last), 1, 1);
    return held;
}

static bool nine_shifts(const char *uuid) {
    staff_shift_row row = {.position = 3, .person = 1, .pay_cents = 4000};
    if (!bench_identity(uuid, row.event)) return false;
    for (row.slot = 1; row.slot <= 9u; row.slot++)
        if (ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row, true) != EVTEST_OK) return false;
    return true;
}

static void t_a_rate_is_not_read_from_a_part_of_the_night(ctest_t *test) {
    CHECK(test, eight_events() && looks(dj_number, "With this: 80.00 EUR"));
    CHECK(test, other_event(ninth, 1, 1));
    CHECK(test, refuses(dj_number, many_events));
}

static void t_a_named_event_that_is_read_has_its_rate(ctest_t *test) {
    CHECK(test, eight_events() && other_event(ninth, 1, 1));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"11111111\",\"number\":2,\"vat\":0", "With this: 80.00 EUR"));
}

static void t_a_named_event_that_is_not_read_has_no_rate(ctest_t *test) {
    CHECK(test, eight_events() && other_event(ninth, 1, 1));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"55555555\",\"number\":2,\"vat\":0", "no such event"));
}

static void t_a_cancelled_event_too_many_leaves_the_rate(ctest_t *test) {
    CHECK(test, eight_events() && other_event(ninth, 1, 3));
    CHECK(test, looks(dj_number, "With this: 80.00 EUR"));
}

static void t_shifts_too_many_leave_the_rate(ctest_t *test) {
    CHECK(test, eight_events() && nine_shifts(gala_first));
    for (char last = '1'; last <= '7'; last++) CHECK(test, nine_shifts(crowd(last)));
    CHECK(test, looks(dj_number, "With this: 80.00 EUR"));
}

CTEST_SUITE("ask_money_entry", {"yes_as_told", t_a_yes_as_the_look_words_it_is_taken},
            {"swap_takes_nothing_back", t_a_swap_before_the_yes_takes_nothing_back},
            {"swap_enters_nothing", t_a_swap_before_the_yes_enters_nothing},
            {"swap_corrects_nothing", t_a_swap_before_the_yes_corrects_nothing},
            {"event_gone_is_said", t_an_event_gone_before_the_yes_is_said},
            {"move_names_what_it_leaves", t_a_move_names_the_event_it_leaves},
            {"looked_at_then_written", t_an_entry_is_looked_at_then_written},
            {"the_yes_writes_once", t_the_yes_writes_it_once},
            {"two_yeses_one_seen", t_two_yeses_with_one_seen_write_once},
            {"a_rate_between", t_a_rate_between_the_look_and_the_yes}, {"a_rate_from_a_part_of_the_night", t_a_rate_is_not_read_from_a_part_of_the_night},
            {"rate_of_a_read_event", t_a_named_event_that_is_read_has_its_rate},
            {"rate_of_an_unread_event", t_a_named_event_that_is_not_read_has_no_rate},
            {"rate_beside_a_cancelled_event", t_a_cancelled_event_too_many_leaves_the_rate}, {"rate_beside_many_shifts", t_shifts_too_many_leave_the_rate},
            {"move_then_take_back", t_a_move_then_a_take_back},
            {"move_onto_taken", t_a_move_onto_a_taken_place_is_refused},
            {"event_found_or_asked", t_the_event_is_found_or_asked},
            {"wrong_event", t_a_wrong_event_is_said},
            {"month_and_part", t_a_month_and_a_further_part}, {"wrong_arguments", t_wrong_arguments_are_said},
            {"wrong_day_line_sum", t_a_wrong_day_line_or_sum_is_said},
            {"month_words", t_a_month_speaks_of_the_month}, {"unknown_month", t_an_unknown_month_is_said},
            {"follows_a_moved_event", t_an_entry_follows_its_moved_event},
            {"moved_event_corrected", t_a_moved_event_is_corrected_where_it_is},
            {"estimate_not_counted", t_an_estimate_that_does_not_count_says_why},
            {"investment_words", t_an_investment_changes_nothing_left},
            {"investment_moved_or_back", t_an_investment_moved_or_taken_back})
