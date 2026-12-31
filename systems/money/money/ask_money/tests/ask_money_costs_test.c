#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_COST_LINE,
    RENAME = MONEY_TOOL_RENAME_COST_LINE,
    POSITION = MONEY_TOOL_SET_COST_POSITION,
    RATE = MONEY_TOOL_SET_COST_RATE,
    CREW = MONEY_TOOL_SET_USUAL_CREW,
    VAT = MONEY_TOOL_SET_INCOME_VAT,
    LIST = MONEY_TOOL_LIST_COSTS,
    ARGUMENTS_MAX = 600,
    FILLED_NUMBERS_LEAST = 2800,
    FILLED_NUMBERS_MAX = 3400,
    FILLED_STEP = 25
};

static const int64_t call_time_us = 1796227200000000;

static char said[ASK_MONEY_TEXT_BYTES + 1];
static uint8_t outcome;
static uint32_t facts;
static char whole[ARGUMENTS_MAX];
static char arguments_of_line[ARGUMENTS_MAX];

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

static bool call(uint16_t tool, const char *arguments) {
    return ask_money_bench_step(tool, arguments, call_time_us) == EVTEST_OK && read_outputs();
}

static bool says(const char *words) {
    return strstr(said, words) != NULL;
}

static bool done(uint16_t tool, const char *arguments, uint32_t seen) {
    (void)snprintf(whole, sizeof whole, "{%s,\"confirm\":true,\"seen\":%u}", arguments, seen);
    return call(tool, whole) && outcome == MONEY_OUTCOME_CHANGED && says("\nDone.");
}

static bool looked(uint16_t tool, const char *arguments) {
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    return call(tool, whole) && outcome == MONEY_OUTCOME_READ && facts == 0 && says("Nothing is changed yet.");
}

static bool turned_down(uint16_t tool, const char *arguments, uint8_t wanted, const char *words) {
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    return call(tool, whole) && outcome == wanted && facts == 0 && says(words);
}

static const char lamp_crew[] = "\"name\":\"Lamp crew\",\"how\":\"per_person_night\"";
static const char hall_line[] = "\"name\":\"Hall\",\"how\":\"per_month\"";
static const char poster_line[] = "\"name\":\"Poster\",\"how\":\"per_night\",\"result\":\"once\"";

static bool three_lines(void) {
    return ask_money_bench_reset() && done(ADD, lamp_crew, 0) && done(ADD, hall_line, 1) && done(ADD, poster_line, 2);
}

static void t_a_line_is_looked_at_then_written_once(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    CHECK(test, looked(ADD, lamp_crew) && says("seen 0.") && says("A new cost line \"Lamp crew\""));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_lines, 0);
    CHECK(test, done(ADD, lamp_crew, 0));
    CHECK_EQ_U64(test, facts, 1);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_lines, 1);
    CHECK_EQ_U64(test, ask_money_bench_costs()->last_fact, 1);
}

static void t_a_new_line_is_refused_in_words(ctest_t *test) {
    CHECK(test, ask_money_bench_reset() && done(ADD, lamp_crew, 0));
    CHECK(test, turned_down(ADD, "\"name\":\"Lamp crew\",\"how\":\"per_person_night\"" ",\"confirm\":true,\"seen\":0",
                                MONEY_OUTCOME_REFUSED, "already a line called"));
    CHECK(test, turned_down(ADD, "\"name\":\"Hall\",\"how\":\"per_month\"" ",\"confirm\":true,\"seen\":0",
                                MONEY_OUTCOME_REFUSED, "a line was added or renamed"));
    CHECK(test, turned_down(ADD, "\"name\":\"Hall\",\"how\":\"per_month\"" ",\"confirm\":true", MONEY_OUTCOME_REFUSED, "confirm needs seen"));
    CHECK(test, turned_down(ADD, "\"name\":\"Fog\"", MONEY_OUTCOME_BAD_ARGUMENTS, "how: required."));
    CHECK(test, turned_down(ADD, "\"name\":\"Fog\",\"how\":\"weekly\"", MONEY_OUTCOME_BAD_ARGUMENTS, "how: per_person_night"));
    CHECK(test, turned_down(ADD, "\"how\":\"per_hour\"", MONEY_OUTCOME_BAD_ARGUMENTS, "name: required."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_lines, 1);
}

static void t_a_rename_keeps_everything_but_the_name(ctest_t *test) {
    CHECK(test, three_lines());
    CHECK(test, turned_down(RENAME, "\"line\":\"hall\",\"name\":\"Hall\"", MONEY_OUTCOME_UNCHANGED, "Unchanged"));
    CHECK(test, turned_down(RENAME, "\"line\":\"nothing\",\"name\":\"X\"", MONEY_OUTCOME_REFUSED, "there is no cost line"));
    CHECK(test, turned_down(RENAME, "\"line\":\"l\",\"name\":\"X\"", MONEY_OUTCOME_REFUSED, "more than one line fits: Lamp crew, Hall"));
    CHECK(test, turned_down(RENAME, "\"line\":\"Hall\",\"name\":\"poster\"", MONEY_OUTCOME_REFUSED, "already a line called"));
    CHECK(test, done(RENAME, "\"line\":\"Hall\",\"name\":\"Room\"", 2));
    CHECK(test, turned_down(RENAME, "\"line\":\"Room\",\"name\":\"Den\",\"confirm\":true,\"seen\":2", MONEY_OUTCOME_REFUSED,
                            "not the newest state"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->line[1].name_bytes, 4);
}

static void t_two_yeses_with_one_seen_write_once(ctest_t *test) {
    const char *arguments = "{\"line\":\"Lamp crew\",\"from\":\"2026-01-01\",\"amount\":7,\"vat\":0,\"confirm\":true,\"seen\":1}";
    CHECK(test, three_lines());
    CHECK(test, call(RATE, arguments) && outcome == MONEY_OUTCOME_CHANGED);
    CHECK(test, call(RATE, "{\"line\":\"Lamp crew\",\"from\":\"2026-01-01\",\"amount\":8,\"vat\":0,\"confirm\":true,\"seen\":1}"));
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_REFUSED);
    CHECK(test, says("a rate was set (change 4)"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_rates, 1);
}

static void t_a_rate_counts_the_nights_it_reaches(ctest_t *test) {
    CHECK(test, three_lines());
    ask_money_bench_took("2026-03-13");
    ask_money_bench_took("2026-03-14");
    ask_money_bench_took("2026-03-21");
    CHECK(test, looked(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-03-14\",\"amount\":7,\"vat\":0,\"days\":\"sat\""));
    CHECK(test, says("2 of the 2 nights with income since 2026-03-14 change. Until now none of them had one."));
    CHECK(test, done(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-01-01\",\"amount\":5,\"vat\":0", 1));
    CHECK(test, looked(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-03-14\",\"amount\":7,\"vat\":0"));
    CHECK(test, says("Until now from 5.00 to 5.00, none on 0."));
    CHECK(test, turned_down(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-02-01\",\"amount\":5,\"vat\":0",
                            MONEY_OUTCOME_UNCHANGED, "Unchanged"));
}

static void t_the_rules_of_a_rate_are_refusals_in_words(ctest_t *test) {
    CHECK(test, three_lines());
    CHECK(test, turned_down(RATE, "\"line\":\"Poster\",\"from\":\"2026-01-01\",\"amount\":5,\"vat\":0",
                            MONEY_OUTCOME_REFUSED, "comes once has no rate"));
    CHECK(test, turned_down(RATE, "\"line\":\"Hall\",\"from\":\"2026-01-02\",\"amount\":5,\"vat\":0",
                            MONEY_OUTCOME_REFUSED, "on the first of a month"));
    CHECK(test, turned_down(RATE, "\"line\":\"Hall\",\"from\":\"2026-01-01\",\"amount\":5,\"vat\":0,\"days\":\"fri\"",
                            MONEY_OUTCOME_REFUSED, "no weekdays and no kind"));
    CHECK(test, turned_down(RATE, "\"line\":\"Hall\",\"from\":\"2026-01-01\",\"amount\":5", MONEY_OUTCOME_BAD_ARGUMENTS,
                            "vat: required"));
    CHECK(test, turned_down(RATE, "\"line\":\"Hall\",\"from\":\"2026-01-01\",\"amount\":5,\"vat\":0,\"none\":true",
                            MONEY_OUTCOME_BAD_ARGUMENTS, "exactly one"));
    CHECK(test, done(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-06-01\",\"none\":true,\"reason\":\"not agreed\"", 1));
    CHECK(test, turned_down(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-05-01\",\"ends\":true", MONEY_OUTCOME_REFUSED,
                            "a rate from 2026-06-01 is stored"));
}

static void t_a_crew_of_several_lines_is_all_or_none(ctest_t *test) {
    CHECK(test, three_lines() && done(ADD, "\"name\":\"Door\",\"how\":\"per_hour\"", 3));
    CHECK(test, turned_down(CREW, "\"from\":\"2026-01-01\",\"lines\":[{\"line\":\"Lamp crew\",\"number\":2},"
                                  "{\"line\":\"Hall\",\"number\":1}]", MONEY_OUTCOME_REFUSED, "no usual crew"));
    CHECK(test, turned_down(CREW, "\"from\":\"2026-01-01\",\"lines\":[{\"line\":\"Lamp crew\",\"number\":2.1}]",
                            MONEY_OUTCOME_BAD_ARGUMENTS, "whole quarters"));
    CHECK(test, looked(CREW, "\"from\":\"2026-01-01\",\"lines\":[{\"line\":\"Lamp crew\",\"number\":2}]"));
    CHECK(test, says("Still without a number: Door"));
    CHECK(test, done(CREW, "\"from\":\"2026-01-01\",\"lines\":[{\"line\":\"Lamp crew\",\"number\":2},"
                           "{\"line\":\"Door\",\"number\":6.5}]", 4));
    CHECK_EQ_U64(test, facts, 2);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_usual, 2);
    CHECK_EQ_U64(test, ask_money_bench_costs()->usual[1].number, 26);
    CHECK(test, turned_down(CREW, "\"from\":\"2026-02-01\",\"lines\":[{\"line\":\"Door\",\"number\":6.5}]",
                            MONEY_OUTCOME_UNCHANGED, "Unchanged"));
}

static void t_the_vat_of_the_income_is_said_per_till(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    CHECK(test, turned_down(VAT, "\"from\":\"2026-01-01\"", MONEY_OUTCOME_BAD_ARGUMENTS, "at least one"));
    CHECK(test, done(VAT, "\"from\":\"2026-01-01\",\"bar_vat\":7", 0));
    CHECK(test, turned_down(VAT, "\"from\":\"2026-02-01\",\"bar_vat\":7", MONEY_OUTCOME_UNCHANGED, "Unchanged"));
    CHECK(test, call(LIST, "{}") && says("VAT in the income: bar 7.00 %, door not known, other tills not known."));
    CHECK(test, turned_down(VAT, "\"from\":\"2026-02-01\",\"door_vat\":3,\"confirm\":true,\"seen\":0",
                            MONEY_OUTCOME_REFUSED, "the VAT of the income was set"));
}

static void t_the_list_reads_the_state(ctest_t *test) {
    CHECK(test, three_lines());
    CHECK(test, done(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-01-01\",\"amount\":7,\"vat\":0,\"days\":\"fri,sat\"", 1));
    CHECK(test, done(CREW, "\"from\":\"2026-01-01\",\"days\":\"fri\",\"lines\":[{\"line\":\"Lamp crew\",\"number\":3}]", 4));
    CHECK(test, call(LIST, "{}") && outcome == MONEY_OUTCOME_READ && facts == 0);
    CHECK(test, says("Lamp crew: per person and night, comes again. Rate, every kind of night: Fri,Sat 7.00 EUR (VAT 0.00 %), how it is paid: not known."));
    CHECK(test, call(LIST, "{\"line\":\"Lamp crew\"}") && says("Usual crew, every kind of night: Fri 3."));
}

static void t_the_list_names_every_line_and_takes_no_argument(ctest_t *test) {
    CHECK(test, three_lines() && call(LIST, "{}"));
    CHECK(test, says("Poster: per night, comes once."));
    CHECK(test, says("Newest change: 3."));
    CHECK(test, turned_down(LIST, "\"name\":\"Hall\"", MONEY_OUTCOME_BAD_ARGUMENTS, "unknown argument: name."));
}

static void t_the_longest_list_fits_and_says_what_it_leaves_out(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    for (uint32_t index = 0; index < COSTS_LINES_CAP; index++) {
        (void)snprintf(arguments_of_line, sizeof arguments_of_line,
                       "\"name\":\"Line %02u of a very long name indeed, padded\",\"how\":\"per_person_night\"", index);
        CHECK(test, done(ADD, arguments_of_line, index));
    }
    CHECK(test, turned_down(ADD, "\"name\":\"One more\",\"how\":\"per_night\"", MONEY_OUTCOME_REFUSED, "is full"));
    CHECK(test, call(LIST, "{}") && says("There is more: call list_costs again with skip_rows "));
    CHECK(test, strlen(said) <= ASK_MONEY_TEXT_BYTES);
}

static bool answered_when_filled(uint16_t tool, uint32_t numbers) {
    static char filled[2u * FILLED_NUMBERS_MAX + 32u];
    size_t used = strlen(strcpy(filled, "{\"line\":[1"));
    for (uint32_t index = 1; index < numbers; index++) {
        filled[used] = ',';
        filled[used + 1u] = '1';
        used += 2u;
    }
    (void)strcpy(filled + used, "]}");
    return ask_money_bench_ask(tool, filled) == EVTEST_OK && read_outputs() && facts == 0 && said[0] != 0;
}

static void t_arguments_of_any_size_get_an_answer(ctest_t *test) {
    CHECK(test, three_lines());
    for (uint16_t tool = ADD; tool <= MONEY_TOOL_SET_NIGHT_COSTS; tool++) {
        for (uint32_t numbers = FILLED_NUMBERS_LEAST; numbers <= FILLED_NUMBERS_MAX; numbers += FILLED_STEP) {
            bool answered = answered_when_filled(tool, numbers);
            CHECK(test, answered);
            if (!answered) return;
        }
    }
}

static void t_arguments_that_leave_no_room_are_refused_in_words(ctest_t *test) {
    uint32_t refused = 0;
    CHECK(test, three_lines());
    for (uint32_t numbers = FILLED_NUMBERS_LEAST; numbers <= FILLED_NUMBERS_MAX; numbers += FILLED_STEP) {
        CHECK(test, answered_when_filled(ADD, numbers));
        if (!says("the arguments are too long")) continue;
        CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_REFUSED);
        CHECK(test, says("Nothing changed."));
        refused++;
    }
    CHECK(test, refused > 0);
}

CTEST_SUITE("ask_money_costs", {"a_line_is_looked_at_then_written_once", t_a_line_is_looked_at_then_written_once},
            {"a_new_line_is_refused_in_words", t_a_new_line_is_refused_in_words},
            {"the_list_names_every_line", t_the_list_names_every_line_and_takes_no_argument},
            {"a_rename_keeps_all_but_the_name", t_a_rename_keeps_everything_but_the_name},
            {"two_yeses_with_one_seen_write_once", t_two_yeses_with_one_seen_write_once},
            {"a_rate_counts_the_nights_it_reaches", t_a_rate_counts_the_nights_it_reaches},
            {"the_rules_of_a_rate_are_refusals", t_the_rules_of_a_rate_are_refusals_in_words},
            {"a_crew_of_several_lines_is_all_or_none", t_a_crew_of_several_lines_is_all_or_none},
            {"the_vat_of_the_income_is_said_per_till", t_the_vat_of_the_income_is_said_per_till},
            {"the_list_reads_the_state", t_the_list_reads_the_state},
            {"the_longest_list_says_what_it_leaves_out", t_the_longest_list_fits_and_says_what_it_leaves_out},
            {"arguments_of_any_size_get_an_answer", t_arguments_of_any_size_get_an_answer},
            {"arguments_that_leave_no_room_are_refused_in_words", t_arguments_that_leave_no_room_are_refused_in_words})
