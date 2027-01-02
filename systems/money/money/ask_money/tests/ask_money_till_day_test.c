#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { TILL_DAY = MONEY_TOOL_SET_TILL_DAY, ARGUMENTS_MAX = 256, ROW_BYTES = 128 };

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static uint8_t outcome;

static int64_t today_us(void) {
    return ask_money_bench_local("2026-12-08", 12, 0) * 1000000;
}

static void keep(const unsigned char *payload, uint32_t bytes) {
    money_answered_money answered;
    uint32_t length = bytes - (uint32_t)sizeof answered;
    memcpy(&answered, payload, sizeof answered);
    outcome = answered.outcome;
    if (length > ASK_MONEY_TEXT_BYTES) length = 0;
    memcpy(said, payload + sizeof answered, length);
    said[length] = 0;
}

static bool call(const char *arguments) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    said[0] = 0;
    outcome = 0;
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    if (ask_money_bench_step(TILL_DAY, whole, today_us()) != EVTEST_OK || ask_money_bench_outputs() == 0) return false;
    if (!ask_money_bench_output_payload(ask_money_bench_outputs() - 1u, &payload, &bytes)) return false;
    keep(payload, bytes);
    return true;
}

static bool answers(const char *arguments, uint8_t wanted, const char *words) {
    return call(arguments) && outcome == wanted && strstr(said, words) != NULL;
}

static bool add_owner(void) {
    static const char texts[] = "Alex Exampleowner@example.org";
    unsigned char bytes[ROW_BYTES] = {0};
    people_added added = {.person = BENCH_OWNER, .name_bytes = 12, .email_bytes = sizeof texts - 13u};
    memcpy(bytes, &added, sizeof added);
    memcpy(bytes + sizeof added, texts, sizeof texts - 1u);
    return ask_money_bench_fold(MONEY_FOREIGN_PEOPLE_ADDED, bytes, sizeof added + sizeof texts - 1u, true) == EVTEST_OK;
}

static bool add_sales(const char *date, int64_t bar, int64_t door) {
    money_sales_night_totals totals = {.night = ask_money_bench_night(date), .bar_cents = bar, .door_cents = door};
    return ask_money_bench_fold(MONEY_SALES_NIGHT_TOTALS_SET, &totals, sizeof totals, true) == EVTEST_OK;
}

static bool setup_venue(void) {
    return ask_money_bench_reset() && add_owner() && add_sales("2026-12-07", 1600, 0);
}

static bool fill_days(void) {
    for (uint32_t index = 0; index < COSTS_DAYS_CAP; index++) {
        money_costs_day_set fact = {.fact = index + 1u,
                                    .person = BENCH_OWNER,
                                    .day = MONEY_COSTS_DAYS_FIRST + (int32_t)index,
                                    .state = MONEY_COSTS_DAY_IS_TILL};
        if (ask_money_bench_fold(MONEY_COSTS_DAY_SET, &fact, sizeof fact, true) != EVTEST_OK) return false;
    }
    return true;
}

static void t_till_day_look_confirm_unchanged_and_turn_round(ctest_t *test) {
    static const char look_till[] = "\"date\":\"2026-12-07\",\"only_till\":true";
    static const char yes_till[] = "\"date\":\"2026-12-07\",\"only_till\":true,\"confirm\":true,\"seen\":0";
    static const char look_night[] = "\"date\":\"2026-12-07\",\"only_till\":false";
    static const char yes_night[] = "\"date\":\"2026-12-07\",\"only_till\":false,\"confirm\":true,\"seen\":1";
    CHECK(test, setup_venue());
    CHECK(test, answers(look_till, MONEY_OUTCOME_READ,
                        "Monday 7 December: only the till. 16.00 EUR of income counts, no staff and no costs are asked."));
    CHECK(test, strstr(said, "seen 0.") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_days, 0);
    CHECK(test, answers(yes_till, MONEY_OUTCOME_CHANGED, "\nDone."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_days, 1);
    CHECK_EQ_U64(test, costs_day_said(ask_money_bench_costs(), ask_money_bench_night("2026-12-07")),
                 MONEY_COSTS_DAY_IS_TILL);
    CHECK(test, answers(look_till, MONEY_OUTCOME_UNCHANGED, "Unchanged"));
    CHECK(test, answers(look_night, MONEY_OUTCOME_READ,
                        "Monday 7 December: a night. Its staff and costs are asked."));
    CHECK(test, strstr(said, "seen 1.") != NULL);
    CHECK(test, answers(yes_night, MONEY_OUTCOME_CHANGED, "\nDone."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_days, 1);
    CHECK_EQ_U64(test, costs_day_said(ask_money_bench_costs(), ask_money_bench_night("2026-12-07")),
                 MONEY_COSTS_DAY_IS_NIGHT);
}

static bool cancel_event(void) {
    calendar_event_set core = {.brand = 1, .kind = 1, .status = 3,
                               .start_utc = ask_money_bench_local("2026-12-07", 23, 0),
                               .end_utc = ask_money_bench_local("2026-12-08", 3, 0)};
    return bench_identity("11111111-1111-4111-8111-111111111111", core.event_id) && ask_money_bench_core(&core);
}

static void t_till_day_refusals_in_words(ctest_t *test) {
    CHECK(test, setup_venue());
    CHECK(test, answers("\"date\":\"2026-12-09\",\"only_till\":true", MONEY_OUTCOME_REFUSED, "later than today"));
    CHECK(test, answers("\"date\":\"2019-12-31\",\"only_till\":true", MONEY_OUTCOME_REFUSED, "from 2020-01-01"));
    CHECK(test, answers("\"date\":\"2026-12-06\",\"only_till\":true", MONEY_OUTCOME_REFUSED, "no sales"));
    CHECK(test, ask_money_bench_event("11111111-1111-4111-8111-111111111111", "2026-12-07", 23, 4));
    CHECK(test, answers("\"date\":\"2026-12-07\",\"only_till\":true", MONEY_OUTCOME_REFUSED, "has an event in the calendar"));
    CHECK(test, cancel_event());
    CHECK(test, answers("\"date\":\"2026-12-07\",\"only_till\":true", MONEY_OUTCOME_REFUSED, "was cancelled"));
    CHECK(test, answers("\"date\":\"2026-12-07\"", MONEY_OUTCOME_BAD_ARGUMENTS, "only_till: required"));
}

static void t_till_day_full_table_and_stale_seen(ctest_t *test) {
    CHECK(test, setup_venue() && add_sales("2020-01-01", 900, 0) && fill_days());
    CHECK(test, answers("\"date\":\"2026-12-07\",\"only_till\":true", MONEY_OUTCOME_REFUSED, "full"));
    CHECK(test, answers("\"date\":\"2020-01-01\",\"only_till\":false,\"confirm\":true,\"seen\":1",
                        MONEY_OUTCOME_REFUSED, "not the newest state"));
    CHECK(test, answers("\"date\":\"2020-01-01\",\"only_till\":false,\"confirm\":true,\"seen\":480",
                        MONEY_OUTCOME_CHANGED, "\nDone."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_days, COSTS_DAYS_CAP);
    CHECK_EQ_U64(test, costs_day_said(ask_money_bench_costs(), MONEY_COSTS_DAYS_FIRST), MONEY_COSTS_DAY_IS_NIGHT);
}

CTEST_SUITE("ask_money_till_day",
            {"till_day_look_confirm_unchanged_and_turn_round", t_till_day_look_confirm_unchanged_and_turn_round},
            {"till_day_refusals_in_words", t_till_day_refusals_in_words},
            {"till_day_full_table_and_stale_seen", t_till_day_full_table_and_stale_seen})
