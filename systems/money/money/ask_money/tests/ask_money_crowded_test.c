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
    ARGUMENTS_MAX = 600,
    LIVE = 1,
    CANCELLED = 3,
    SHIFTS_EACH = 9
};

static const int64_t call_time_us = 1796227200000000;
static const char night_day[] = "2026-11-06";
static const char ninth[] = "55555555-5555-4555-8555-555555555555";
static const char dj_number[] = "\"line\":\"DJ\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0";
static const char ninth_usher[] = "\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"55555555\",\"number\":2,\"vat\":0";
static const char ninth_fee[] = "\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"55555555\",\"amount\":25,\"vat\":0";

static char said[ASK_MONEY_TEXT_BYTES + 1];

static void keep(const unsigned char *payload, uint32_t bytes, money_answered_money *answered) {
    uint32_t length = bytes - (uint32_t)sizeof *answered;
    memcpy(answered, payload, sizeof *answered);
    if (length > ASK_MONEY_TEXT_BYTES) length = 0;
    memcpy(said, payload + sizeof *answered, length);
    said[length] = 0;
}

static bool answers(uint16_t tool, const char *arguments, uint8_t wanted, const char *words) {
    static char whole[ARGUMENTS_MAX];
    const unsigned char *payload = NULL;
    money_answered_money answered = {.outcome = 0};
    uint32_t bytes = 0;
    said[0] = 0;
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    if (ask_money_bench_step(tool, whole, call_time_us) != EVTEST_OK || ask_money_bench_outputs() == 0) return false;
    if (!ask_money_bench_output_payload(ask_money_bench_outputs() - 1u, &payload, &bytes)) return false;
    keep(payload, bytes, &answered);
    return answered.outcome == wanted && strstr(said, words) != NULL;
}

static bool looks(const char *arguments, const char *words) {
    return answers(COST, arguments, MONEY_OUTCOME_READ, words);
}

static bool refuses(const char *arguments, const char *words) {
    return answers(COST, arguments, MONEY_OUTCOME_REFUSED, words);
}

static bool done(uint16_t tool, const char *arguments, uint32_t seen) {
    static char yes[ARGUMENTS_MAX];
    (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%u", arguments, seen);
    return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

static const char *crowd(uint32_t number) {
    static char uuid[] = "44444400-4444-4444-8444-444444444444";
    uuid[6] = "0123456789"[number / 10u];
    uuid[7] = "0123456789"[number % 10u];
    return uuid;
}

static bool event_of(const char *uuid, uint8_t status) {
    int64_t start = ask_money_bench_local(night_day, 20, 0);
    calendar_event_set core = {.brand = 1, .status = status, .kind = 1, .start_utc = start, .end_utc = start + BENCH_HOUR_S};
    return bench_identity(uuid, core.event_id) && ask_money_bench_core(&core);
}

static bool events(uint32_t count) {
    bool held = ask_money_bench_reset() && done(ADD, "\"name\":\"DJ\",\"how\":\"per_night\"", 0) &&
                done(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"", 1) &&
                done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"amount\":40,\"vat\":0", 1) &&
                done(RATE, "\"line\":\"Ushers\",\"from\":\"2026-11-01\",\"amount\":40,\"vat\":0", 2);
    for (uint32_t number = 1; number <= count; number++) held = held && event_of(crowd(number), LIVE);
    ask_money_bench_took(night_day);
    return held;
}

static bool nine_shifts(const char *uuid) {
    staff_shift_row row = {.position = 3, .person = 1, .pay_cents = 4000};
    if (!bench_identity(uuid, row.event)) return false;
    for (row.slot = 1; row.slot <= SHIFTS_EACH; row.slot++)
        if (ask_money_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row, true) != EVTEST_OK) return false;
    return true;
}

static bool series_of_its_own(const char *uuid) {
    calendar_put_event_series link = {.series_id = {7}};
    return bench_identity(uuid, link.event_id) &&
           ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK;
}

static uint32_t times_said(const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(said, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}

static void t_one_event_is_taken_without_a_name(ctest_t *test) {
    CHECK(test, events(1));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0", "With this: 80.00 EUR"));
    CHECK(test, looks(dj_number, "With this: 80.00 EUR"));
}

static void t_the_rate_is_read_from_every_event(ctest_t *test) {
    CHECK(test, events(8) && event_of(ninth, LIVE));
    CHECK(test, looks(dj_number, "With this: 80.00 EUR"));
}

static void t_the_ninth_event_is_found_by_its_name(ctest_t *test) {
    CHECK(test, events(8) && event_of(ninth, LIVE));
    CHECK(test, looks(ninth_usher, "With this: 80.00 EUR"));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"44444401\",\"number\":2,\"vat\":0", "With this: 80.00 EUR"));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"99999999\",\"number\":2,\"vat\":0", "no such event"));
    CHECK_EQ_U64(test, times_said("\n"), 9);
    CHECK(test, strstr(said, "\n55555555 ") != NULL);
}

static void t_the_entry_of_the_ninth_event_is_found_again(ctest_t *test) {
    CHECK(test, events(8) && event_of(ninth, LIVE));
    CHECK(test, done(COST, ninth_fee, 4));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"55555555\",\"amount\":30,\"vat\":0", "Now: 25.00 EUR entered by an owner"));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"55555555\",\"take_back\":true", "Take back entry 1"));
}

static void t_a_name_the_ninth_event_shares_is_asked_about(ctest_t *test) {
    CHECK(test, events(8) && event_of(ninth, LIVE));
    CHECK(test, ask_money_bench_draft(crowd(1), "Gala") && ask_money_bench_draft(ninth, "Gala"));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"Gala\",\"number\":2,\"vat\":0", "more than one event fits"));
    CHECK_EQ_U64(test, times_said(" Gala"), 2);
}

static void t_events_that_are_not_listed_are_counted(ctest_t *test) {
    CHECK(test, events(17));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0", "\nand 1 more."));
    CHECK_EQ_U64(test, times_said("\n444444"), 16);
    CHECK(test, events(16));
    CHECK(test, refuses("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0", "more than one event fits"));
    CHECK_EQ_U64(test, times_said("more."), 0);
}

static void t_the_ninth_event_can_have_another_rate(ctest_t *test) {
    CHECK(test, events(8) && event_of(ninth, LIVE) && series_of_its_own(ninth));
    CHECK(test, ask_money_bench_draft(ninth, "Extra"));
    CHECK(test, done(RATE, "\"line\":\"DJ\",\"kind\":\"Extra\",\"from\":\"2026-11-01\",\"amount\":60,\"vat\":0", 3));
    CHECK(test, refuses(dj_number, "that night has two rates for this line"));
    CHECK(test, looks(ninth_usher, "With this: 80.00 EUR"));
}

static void t_cancelled_events_leave_the_rate(ctest_t *test) {
    CHECK(test, events(1));
    for (uint32_t number = 2; number <= 18; number++) CHECK(test, event_of(crowd(number), CANCELLED));
    CHECK(test, looks(dj_number, "With this: 80.00 EUR"));
    CHECK(test, looks("\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"number\":2,\"vat\":0", "With this: 80.00 EUR"));
}

static void t_shifts_too_many_leave_the_rate(ctest_t *test) {
    CHECK(test, events(8));
    for (uint32_t number = 1; number <= 8; number++) CHECK(test, nine_shifts(crowd(number)));
    CHECK(test, looks(dj_number, "With this: 80.00 EUR"));
}

CTEST_SUITE("ask_money_crowded",
            {"one_event_is_taken_without_a_name", t_one_event_is_taken_without_a_name},
            {"the_rate_is_read_from_every_event", t_the_rate_is_read_from_every_event},
            {"the_ninth_event_is_found_by_its_name", t_the_ninth_event_is_found_by_its_name},
            {"the_entry_of_the_ninth_event_is_found_again", t_the_entry_of_the_ninth_event_is_found_again},
            {"a_name_the_ninth_event_shares_is_asked_about", t_a_name_the_ninth_event_shares_is_asked_about},
            {"events_that_are_not_listed_are_counted", t_events_that_are_not_listed_are_counted},
            {"the_ninth_event_can_have_another_rate", t_the_ninth_event_can_have_another_rate},
            {"cancelled_events_leave_the_rate", t_cancelled_events_leave_the_rate},
            {"shifts_too_many_leave_the_rate", t_shifts_too_many_leave_the_rate})
