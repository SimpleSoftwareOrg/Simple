#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_COST_LINE,
    RATE = MONEY_TOOL_SET_COST_RATE,
    CREW = MONEY_TOOL_SET_USUAL_CREW,
    VAT = MONEY_TOOL_SET_INCOME_VAT,
    LIST = MONEY_TOOL_LIST_COSTS,
    ARGUMENTS_MAX = 6000,
    NIGHTS = 12,
    LINES_MOST = 48,
    CREW_MOST = 24,
    NUMBERS = 70,
    PAGES_MOST = 100,
    TURNS = 40,
    ROUNDS = 8
};

static const int64_t call_time_us = 1796227200000000;

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static char crew[ARGUMENTS_MAX];
static uint8_t outcome;
static uint32_t facts;
static uint64_t drawn_from = 17;
static costs_book before;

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
    facts = 0;
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    if (ask_money_bench_step(tool, whole, call_time_us) != EVTEST_OK || ask_money_bench_outputs() == 0) return false;
    facts = ask_money_bench_outputs() - 1u;
    if (!ask_money_bench_output_payload(facts, &payload, &bytes)) return false;
    keep(payload, bytes);
    return true;
}

static bool says(const char *words) {
    return strstr(said, words) != NULL;
}

static bool answers(uint16_t tool, const char *arguments, uint8_t wanted, const char *words) {
    return call(tool, arguments) && outcome == wanted && facts == 0 && says(words);
}

static bool yes(uint16_t tool, const char *arguments) {
    static char given[ARGUMENTS_MAX];
    const char *named = NULL;
    if (!call(tool, arguments) || outcome != MONEY_OUTCOME_READ || facts != 0) return false;
    named = strstr(said, "confirm true and seen ");
    if (named == NULL) return false;
    (void)snprintf(given, sizeof given, "%s,\"confirm\":true,\"seen\":%ld", arguments, strtol(named + 22, NULL, 10));
    return call(tool, given) && outcome == MONEY_OUTCOME_CHANGED && says("\nDone.");
}

static const char *const night_dates[NIGHTS] = {"2026-11-05", "2026-11-06", "2026-11-07", "2026-11-12",
                                                "2026-11-13", "2026-11-14", "2026-11-19", "2026-11-20",
                                                "2026-11-21", "2026-11-26", "2026-11-27", "2026-11-28"};

static bool series_set(const char *uuid, uint8_t digit) {
    calendar_put_event_series link;
    memset(&link, 0, sizeof link);
    if (!bench_identity(uuid, link.event_id)) return false;
    memset(link.series_id, digit, sizeof link.series_id);
    return ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK;
}

static bool one_night(uint32_t index) {
    char uuid[40];
    bool gala = index % 3 == 0;
    (void)snprintf(uuid, sizeof uuid, "%08x-1111-4111-8111-111111111111", index + 1);
    if (!ask_money_bench_event(uuid, night_dates[index], 22, 6)) return false;
    if (!ask_money_bench_draft(uuid, gala ? "Gala" : "Plain")) return false;
    if (gala && !series_set(uuid, 0xab)) return false;
    ask_money_bench_took(night_dates[index]);
    return true;
}

static bool venue(void) {
    if (!ask_money_bench_reset()) return false;
    for (uint32_t index = 0; index < NIGHTS; index++) {
        if (!one_night(index)) return false;
    }
    return yes(ADD, "\"name\":\"Lamp crew\",\"how\":\"per_person_night\"") &&
           yes(ADD, "\"name\":\"Player\",\"how\":\"share_of_door\"");
}

static void t_an_end_is_for_every_day_and_kind(ctest_t *test) {
    static const char words[] = "a line ends for every day and every kind of night";
    CHECK(test, venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0"));
    CHECK(test, answers(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"ends\":true,\"days\":\"fri\"", MONEY_OUTCOME_BAD_ARGUMENTS, words));
    CHECK(test, answers(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"ends\":true,\"kind\":\"Gala\"", MONEY_OUTCOME_BAD_ARGUMENTS, words));
}

static void t_a_kind_before_an_end_counts_only_until_the_end(ctest_t *test) {
    CHECK(test, venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"ends\":true"));
    CHECK(test, call(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":90,\"vat\":0,\"kind\":\"Gala\""));
    CHECK(test, says("\n3 of the 4 nights with income since 2026-11-01 change."));
}

static void t_how_it_is_paid_is_a_change(ctest_t *test) {
    CHECK(test, venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0,\"paid\":\"cash\""));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-15\",\"amount\":70,\"vat\":0,\"paid\":\"bank\""));
}

static void t_a_kind_keeps_a_sum_of_its_own(ctest_t *test) {
    static const char gala[] = "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0,\"kind\":\"Gala\"";
    CHECK(test, venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0"));
    CHECK(test, call(RATE, gala));
    CHECK(test, says("\nNo night changes now; Gala keeps 70.00 also when the general rate changes."));
    CHECK(test, yes(RATE, gala));
    CHECK(test, answers(RATE, gala, MONEY_OUTCOME_UNCHANGED, "Unchanged"));
    CHECK(test, yes(CREW, "\"from\":\"2026-11-01\",\"lines\":[{" "\"line\":\"Lamp crew\",\"number\":2}]"));
    CHECK(test, yes(CREW, "\"from\":\"2026-11-01\",\"kind\":\"Gala\",\"lines\":[{" "\"line\":\"Lamp crew\",\"number\":2}]"));
}

static void long_name(char *name, size_t room, uint32_t index) {
    (void)snprintf(name, room, "Line of a cost with a really long name, no %02u!!", index);
}

static bool long_lines(uint32_t count) {
    char name[64];
    char arguments[200];
    if (!ask_money_bench_reset()) return false;
    for (uint32_t index = 0; index < count; index++) {
        long_name(name, sizeof name, index);
        (void)snprintf(arguments, sizeof arguments, "\"name\":\"%s\",\"how\":\"per_person_night\"", name);
        if (!yes(ADD, arguments)) return false;
    }
    return true;
}

static void compose_crew(uint32_t count) {
    char name[64];
    size_t used = (size_t)snprintf(crew, sizeof crew, "\"from\":\"2026-11-01\",\"lines\":[");
    for (uint32_t index = 0; index < count; index++) {
        long_name(name, sizeof name, index);
        used += (size_t)snprintf(crew + used, sizeof crew - used, "%s{\"line\":\"%s\",\"number\":200}",
                                 index == 0 ? "" : ",", name);
    }
    (void)snprintf(crew + used, sizeof crew - used, "]");
}

static void t_a_crew_of_24_lines_is_read_whole(ctest_t *test) {
    CHECK(test, long_lines(LINES_MOST));
    compose_crew(CREW_MOST);
    CHECK(test, call(CREW, crew) && outcome == MONEY_OUTCOME_READ);
    CHECK(test, says("Still without a number: ") && says("call again with confirm true and seen 24."));
    CHECK(test, yes(CREW, crew));
    CHECK_EQ_U64(test, facts, CREW_MOST);
    compose_crew(CREW_MOST + 1);
    CHECK(test, answers(CREW, crew, MONEY_OUTCOME_BAD_ARGUMENTS, "at most 24"));
}

static uint32_t counted_in(const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(said, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}

static uint32_t read_all(const char *first, const char *row) {
    char arguments[200];
    uint32_t count = 0;
    long offset = 0;
    for (uint32_t page = 0; page < PAGES_MOST; page++) {
        const char *more = NULL;
        (void)snprintf(arguments, sizeof arguments, "%s\"skip_rows\":%ld", first, offset);
        if (!call(LIST, arguments) || outcome != MONEY_OUTCOME_READ) return 0;
        count += counted_in(row);
        more = strstr(said, "skip_rows ");
        if (more == NULL) return count;
        offset = strtol(more + 10, NULL, 10);
    }
    return 0;
}

static void t_48_lines_are_read_by_following_the_offsets(ctest_t *test) {
    CHECK(test, long_lines(LINES_MOST));
    CHECK_EQ_U64(test, read_all("", ": per person and night"), LINES_MOST);
}

static void t_70_numbers_of_one_line_are_read_by_following_the_offsets(ctest_t *test) {
    char arguments[200];
    CHECK(test, ask_money_bench_reset() && yes(ADD, "\"name\":\"Lamp crew\",\"how\":\"per_person_night\""));
    for (uint32_t index = 0; index < NUMBERS; index++) {
        (void)snprintf(arguments, sizeof arguments, "\"from\":\"2026-%02u-%02u\",\"lines\":[{" "\"line\":\"Lamp crew\",\"number\":%u}]",
                       1 + index / 28, 1 + index % 28, index + 1);
        CHECK(test, yes(CREW, arguments));
    }
    CHECK_EQ_U64(test, read_all("\"line\":\"Lamp crew\",", "usual crew: "), NUMBERS);
}

static void t_a_share_shows_its_vat_and_how_it_is_paid(ctest_t *test) {
    CHECK(test, venue());
    CHECK(test, yes(RATE, "\"line\":\"Player\",\"from\":\"2026-11-01\",\"amount\":35,\"vat\":7,\"about\":true,\"paid\":\"bank\""));
    CHECK(test, call(LIST, "") && says("every day 35.00 % (VAT 7.00 %, about), paid by bank."));
}

static void t_a_rate_is_taken_back(ctest_t *test) {
    static const char back[] = "\"line\":\"Lamp crew\",\"from\":\"2026-11-15\",\"take_back\":true";
    CHECK(test, venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-15\",\"amount\":90,\"vat\":0"));
    CHECK(test, call(RATE, back) && says("Afterwards, on that day: Rate, every kind of night: every day 70.00 EUR"));
    CHECK(test, says("\n6 of the 6 nights with income since 2026-11-15 change."));
}

static void t_a_rate_taken_back_is_gone(ctest_t *test) {
    static const char back[] = "\"line\":\"Lamp crew\",\"from\":\"2026-11-15\",\"take_back\":true";
    CHECK(test, venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-15\",\"amount\":90,\"vat\":0"));
    CHECK(test, yes(RATE, back));
    CHECK(test, answers(RATE, back, MONEY_OUTCOME_REFUSED, "nothing stored from this day fits"));
    CHECK(test, call(LIST, "") && says("every day 70.00 EUR"));
}

static void t_two_facts_of_a_day_are_named_not_taken(ctest_t *test) {
    CHECK(test, venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0,\"days\":\"fri\""));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":90,\"vat\":0,\"days\":\"sat\""));
    CHECK(test, answers(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"take_back\":true", MONEY_OUTCOME_REFUSED,
                        "more than one stored fact fits:"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"take_back\":true,\"days\":\"sat\""));
}

static void t_a_day_far_ahead_is_refused_and_a_late_one_can_be_freed(ctest_t *test) {
    CHECK(test, venue());
    CHECK(test, answers(RATE, "\"line\":\"Lamp crew\",\"from\":\"2036-12-01\",\"amount\":70,\"vat\":0", MONEY_OUTCOME_BAD_ARGUMENTS,
                        "a day in 2036 is far ahead; is the year right?"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2027-12-01\",\"amount\":70,\"vat\":0"));
    CHECK(test, answers(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-12-01\",\"ends\":true", MONEY_OUTCOME_REFUSED, "a rate from 2027-12-01"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2027-12-01\",\"take_back\":true"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-12-01\",\"ends\":true"));
}

static void t_a_crew_and_a_vat_are_taken_back(ctest_t *test) {
    CHECK(test, venue() && yes(CREW, "\"from\":\"2026-11-01\",\"lines\":[{" "\"line\":\"Lamp crew\",\"number\":2}]"));
    CHECK(test, yes(CREW, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"take_back\":true"));
    CHECK(test, call(LIST, "\"line\":\"Lamp crew\",\"skip_rows\":0") && !says("usual crew: "));
    CHECK(test, yes(VAT, "\"from\":\"2026-11-01\",\"bar_vat\":7,\"door_vat\":3"));
    CHECK(test, yes(VAT, "\"from\":\"2026-11-01\",\"bar_vat\":7,\"take_back\":true"));
    CHECK(test, call(LIST, "") && says("bar not known, door 3.00 %"));
}

static const char bar_back[] = "\"from\":\"2026-11-01\",\"bar_vat\":0,\"take_back\":true";

static void t_a_vat_question_names_only_the_part_taken_back(ctest_t *test) {
    CHECK(test, venue() && yes(VAT, "\"from\":\"2026-11-01\",\"bar_vat\":20,\"door_vat\":9"));
    CHECK(test, call(VAT, bar_back) && says(": bar 20.00 % (change "));
    CHECK(test, says("Afterwards, on that day: VAT in the income: bar not known, door 9.00 %"));
}

static void t_a_corrected_part_and_the_one_beside_it_are_named_alone(ctest_t *test) {
    CHECK(test, venue() && yes(VAT, "\"from\":\"2026-11-01\",\"bar_vat\":20,\"door_vat\":9"));
    CHECK(test, yes(VAT, "\"from\":\"2026-11-01\",\"bar_vat\":0"));
    CHECK(test, call(VAT, bar_back) && says(": bar 0.00 % (change "));
    CHECK(test, call(VAT, "\"from\":\"2026-11-01\",\"door_vat\":0,\"take_back\":true") && says(": door 9.00 % (change "));
}

static const char end_day_back[] = "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"take_back\":true";

static bool ended_then(const char *rate) {
    return venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0") &&
           yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"ends\":true") && yes(RATE, rate);
}

static void t_an_end_and_a_friday_rate_of_a_day_are_named(ctest_t *test) {
    CHECK(test, ended_then("\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"amount\":90,\"vat\":0,\"days\":\"fri\""));
    CHECK(test, answers(RATE, end_day_back, MONEY_OUTCOME_REFUSED, "more than one stored fact fits:"));
    CHECK(test, says("\nFri 90.00") && says("\nthe line ends (change ") && says("), for all days"));
}

static void t_a_friday_rate_is_taken_first_then_the_end(ctest_t *test) {
    CHECK(test, ended_then("\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"amount\":90,\"vat\":0,\"days\":\"fri\""));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"take_back\":true,\"days\":\"fri\""));
    CHECK(test, call(RATE, end_day_back) && says(": the line ends (change "));
    CHECK(test, yes(RATE, end_day_back));
}

static void t_an_end_is_taken_by_all_days_then_the_friday_rate(ctest_t *test) {
    CHECK(test, ended_then("\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"amount\":90,\"vat\":0,\"days\":\"fri\""));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"take_back\":true,\"days\":\"all\""));
    CHECK(test, call(RATE, end_day_back) && says(": Fri 90.00"));
    CHECK(test, yes(RATE, end_day_back));
}

static void t_a_rate_for_all_days_hides_the_end_until_taken_back(ctest_t *test) {
    CHECK(test, ended_then("\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"amount\":90,\"vat\":0"));
    CHECK(test, call(RATE, end_day_back) && says(": every day 90.00"));
    CHECK(test, call(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"take_back\":true,\"days\":\"all\"") && says(": every day 90.00"));
    CHECK(test, yes(RATE, end_day_back));
    CHECK(test, call(RATE, end_day_back) && says(": the line ends (change "));
}

static void t_an_end_alone_is_found_without_days(ctest_t *test) {
    CHECK(test, venue() && yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-01\",\"amount\":70,\"vat\":0"));
    CHECK(test, yes(RATE, "\"line\":\"Lamp crew\",\"from\":\"2026-11-20\",\"ends\":true"));
    CHECK(test, yes(RATE, end_day_back));
    CHECK(test, call(LIST, "") && says("every day 70.00 EUR"));
}

static uint32_t chance(uint32_t most) {
    drawn_from = drawn_from * 6364136223846793005u + 1442695040888963407u;
    return (uint32_t)(drawn_from >> 33) % most;
}

static void draw(char *text, size_t room) {
    static const char *const days[] = {"", ",\"days\":\"fri\"", ",\"days\":\"fri,sat\""};
    static const char *const kinds[] = {"", ",\"kind\":\"Gala\""};
    uint32_t what = chance(8);
    const char *from = night_dates[chance(NIGHTS)];
    const char *day = days[chance(3)];
    const char *kind = kinds[chance(2)];
    if (what == 0) (void)snprintf(text, room, "\"line\":\"Lamp crew\",\"from\":\"%s\",\"ends\":true", from);
    else if (what == 1) (void)snprintf(text, room, "\"line\":\"Lamp crew\",\"from\":\"%s\",\"none\":true%s%s", from, day, kind);
    else if (what == 2) (void)snprintf(text, room, "\"line\":\"Lamp crew\",\"from\":\"%s\",\"take_back\":true%s%s", from, day, kind);
    else (void)snprintf(text, room, "\"line\":\"Lamp crew\",\"from\":\"%s\",\"amount\":%u,\"vat\":0%s%s", from, 10 * (1 + chance(3)), day, kind);
}

static uint32_t changed_nights(void) {
    uint32_t changed = 0;
    for (uint32_t night = 0; night < NIGHTS; night++) {
        costs_when when = {.day = ask_money_bench_night(night_dates[night])};
        costs_rate_answer old;
        costs_rate_answer now;
        when.weekday = costs_weekday(when.day);
        if (night % 3 == 0) memset(when.series, 0xab, sizeof when.series);
        old = costs_rate_for(&before, 1, &when);
        now = costs_rate_for(ask_money_bench_costs(), 1, &when);
        if (old.kind != now.kind || old.amount != now.amount || old.vat != now.vat) changed++;
    }
    return changed;
}

static bool turn(uint32_t *written) {
    char text[200];
    const char *line = NULL;
    long named = 0;
    draw(text, sizeof text);
    before = *ask_money_bench_costs();
    if (!call(RATE, text)) return false;
    if (outcome != MONEY_OUTCOME_READ) return facts == 0;
    line = strstr(said, " of the ");
    if (line == NULL) return false;
    while (line > said && line[-1] != '\n') line--;
    named = strtol(line, NULL, 10);
    (*written)++;
    return yes(RATE, text) && named == (long)changed_nights();
}

static void t_the_count_of_the_question_is_what_changes(ctest_t *test) {
    uint32_t written = 0;
    for (uint32_t round = 0; round < ROUNDS; round++) {
        CHECK(test, venue());
        for (uint32_t index = 0; index < TURNS; index++) CHECK(test, turn(&written));
    }
    CHECK(test, written > 100);
}

CTEST_SUITE("ask_money_costs_back",
            {"an_end_is_for_every_day_and_kind", t_an_end_is_for_every_day_and_kind},
            {"a_kind_before_an_end_counts_only_until_the_end", t_a_kind_before_an_end_counts_only_until_the_end},
            {"how_it_is_paid_is_a_change", t_how_it_is_paid_is_a_change},
            {"a_kind_keeps_a_sum_of_its_own", t_a_kind_keeps_a_sum_of_its_own},
            {"a_crew_of_24_lines_is_read_whole", t_a_crew_of_24_lines_is_read_whole},
            {"48_lines_are_read_by_following_the_offsets", t_48_lines_are_read_by_following_the_offsets},
            {"70_numbers_of_one_line_are_read_by_following_the_offsets",
             t_70_numbers_of_one_line_are_read_by_following_the_offsets},
            {"a_share_shows_its_vat_and_how_it_is_paid", t_a_share_shows_its_vat_and_how_it_is_paid},
            {"a_rate_is_taken_back", t_a_rate_is_taken_back},
            {"a_rate_taken_back_is_gone", t_a_rate_taken_back_is_gone},
            {"two_facts_of_a_day_are_named_not_taken", t_two_facts_of_a_day_are_named_not_taken},
            {"a_day_far_ahead_is_refused_and_a_late_one_can_be_freed",
             t_a_day_far_ahead_is_refused_and_a_late_one_can_be_freed},
            {"a_crew_and_a_vat_are_taken_back", t_a_crew_and_a_vat_are_taken_back},
            {"the_count_of_the_question_is_what_changes", t_the_count_of_the_question_is_what_changes},
            {"an_end_and_a_friday_rate_of_a_day_are_named", t_an_end_and_a_friday_rate_of_a_day_are_named},
            {"a_friday_rate_is_taken_first_then_the_end", t_a_friday_rate_is_taken_first_then_the_end},
            {"an_end_is_taken_by_all_days_then_the_friday_rate", t_an_end_is_taken_by_all_days_then_the_friday_rate},
            {"a_rate_for_all_days_hides_the_end_until_taken_back", t_a_rate_for_all_days_hides_the_end_until_taken_back},
            {"an_end_alone_is_found_without_days", t_an_end_alone_is_found_without_days},
            {"a_vat_question_names_only_the_part_taken_back", t_a_vat_question_names_only_the_part_taken_back},
            {"a_corrected_part_and_the_one_beside_it_are_named_alone",
             t_a_corrected_part_and_the_one_beside_it_are_named_alone})
