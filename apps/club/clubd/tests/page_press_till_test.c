#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_rules/costs_rules.h"

static const char TILL_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=money\n";
static const char TILL_GAPS_LOOK[] = "/look?at=/money/2026-12/gaps&wide=390&line=38";
static const char TILL_MONTH_LOOK[] = "/look?at=/money/2026-12&wide=390&line=38";

static bool till_call(const char *arguments) {
    return keys_kit_call("caller01", "money", arguments);
}

static bool till_stage(void) {
    if (!page_ask_start(TILL_ON)) return false;
    if (!month_kit_call("money", "\"action\":\"set_income_vat\",\"from\":\"2026-01-01\",\"bar_vat\":0,\"door_vat\":0")) return false;
    if (!month_kit_income(7, 1600)) return false;
    if (!month_kit_call("money", "\"action\":\"add_cost_line\",\"name\":\"Sound\",\"how\":\"per_person_night\"")) return false;
    if (!month_kit_call("money", "\"action\":\"set_cost_rate\",\"line\":\"Sound\",\"from\":\"2026-01-01\",\"amount\":50,\"vat\":0")) return false;
    clubd_kit_sim.client_count = 0;
    return true;
}

static const costs_book *till_book(void) {
    uint32_t bytes = 0u;
    const costs_book *book = hostsim_state(&clubd_kit_sim, CLUB_MONEY, "money.costs", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static int32_t till_day_number(const char *date) {
    int32_t day = 0;
    return eutime_day_from_text(core_str_from_cstr(date), &day) ? day : -1;
}

static int64_t till_read_seen(void) {
    const char *mark = strstr(keys_kit_reply, "seen ");
    int64_t value = 0;
    if (mark == NULL) return -1;
    mark += 5;
    if (*mark < '0' || *mark > '9') return -1;
    while (*mark >= '0' && *mark <= '9') {
        if (value > (INT64_MAX - 9) / 10) return -1;
        value = value * 10 + (int64_t)(*mark - '0');
        mark++;
    }
    return value;
}

static bool till_confirm_direct(bool only_till) {
    char look[128];
    char confirm[192];
    int64_t seen;
    int written = snprintf(look, sizeof look, "\"action\":\"set_till_day\",\"date\":\"2026-12-07\",\"only_till\":%s",
                           only_till ? "true" : "false");
    if (written <= 0 || (size_t)written >= sizeof look || !till_call(look)) return false;
    seen = till_read_seen();
    if (seen < 0) return false;
    written = snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", look, (long long)seen);
    return written > 0 && (size_t)written < sizeof confirm && till_call(confirm);
}

static bool till_press_confirm(ctest_t *test, const char *body, const char *expect_ask) {
    CHECK_EQ_U64(test, page_ask_send(body, "page01"), 200);
    if (!page_kit_says("\"outcome\":\"ask\"") || !page_kit_says("\"title\":\"Save the day?\"")) return false;
    if (!page_kit_says(expect_ask) || !page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    return strcmp(page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}") == 0;
}

static void t_open_day_asks_calm_and_marks_till(ctest_t *test) {
    static const char body[] =
        "{\"tap\":\"money.set_till_day\",\"fields\":{\"date\":\"2026-12-07\",\"only_till\":true},"
        "\"number\":\"11111111111111111111111111111111\"}";
    CHECK(test, till_stage());
    CHECK_EQ_U64(test, page_kit_get(TILL_GAPS_LOOK, "page01"), 200);
    CHECK(test, page_kit_says("Days without an event") && page_kit_says("Only the till?"));
    CHECK(test, page_kit_says("Nothing else is missing.") && !page_kit_says("\"kind\":\"done\""));
    CHECK(test, till_press_confirm(test, body, "only the till"));
    CHECK_EQ_U64(test, costs_day_said(till_book(), till_day_number("2026-12-07")), MONEY_COSTS_DAY_IS_TILL);
    CHECK_EQ_U64(test, page_kit_get(TILL_GAPS_LOOK, "page01"), 200);
    CHECK(test, !page_kit_says("\"state\":\"open\"") && page_kit_says("\"kind\":\"done\""));
}

static void t_night_answer_moves_day_into_night_questions(ctest_t *test) {
    static const char body[] =
        "{\"tap\":\"money.set_till_day\",\"fields\":{\"date\":\"2026-12-07\",\"only_till\":false},"
        "\"number\":\"22222222222222222222222222222222\"}";
    CHECK(test, till_stage());
    CHECK(test, till_press_confirm(test, body, "a night. Its staff and costs are asked."));
    CHECK_EQ_U64(test, costs_day_said(till_book(), till_day_number("2026-12-07")), MONEY_COSTS_DAY_IS_NIGHT);
    CHECK_EQ_U64(test, page_kit_get(TILL_GAPS_LOOK, "page01"), 200);
    CHECK(test, !page_kit_says("\"state\":\"open\"") && page_kit_says("\"id\":\"night-07\""));
}

static void t_second_person_meanwhile_refuses_yes(ctest_t *test) {
    static const char body[] =
        "{\"tap\":\"money.set_till_day\",\"fields\":{\"date\":\"2026-12-07\",\"only_till\":true},"
        "\"number\":\"33333333333333333333333333333333\"}";
    CHECK(test, till_stage());
    CHECK_EQ_U64(test, page_ask_send(body, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"ask\"") && page_ask_read_number(page_ask_number));
    CHECK(test, till_confirm_direct(false));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("Something changed meanwhile"));
    CHECK_EQ_U64(test, costs_day_said(till_book(), till_day_number("2026-12-07")), MONEY_COSTS_DAY_IS_NIGHT);
}

static void t_non_owner_and_unsigned_are_refused(ctest_t *test) {
    static const char body[] =
        "{\"tap\":\"money.set_till_day\",\"fields\":{\"date\":\"2026-12-07\",\"only_till\":true},"
        "\"number\":\"44444444444444444444444444444444\"}";
    CHECK(test, till_stage());
    CHECK_EQ_U64(test, page_ask_send(body, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK_EQ_U64(test, page_ask_send(body, NULL), 401);
    CHECK_EQ_U64(test, till_book()->n_days, 0u);
    CHECK_EQ_U64(test, page_kit_get(TILL_MONTH_LOOK, "page02"), 200);
    CHECK(test, !page_kit_says("Days without an event") && !page_kit_says("1600"));
}

static bool till_month_says(const char *first, const char *second) {
    return page_kit_get(TILL_MONTH_LOOK, "page01") == 200 && page_kit_says(first) && page_kit_says(second);
}

static void t_month_page_shows_open_and_till_day(ctest_t *test) {
    CHECK(test, till_stage());
    CHECK(test, till_month_says("\"missing_count\":1", "\"name\":\"No event\""));
    CHECK(test, page_kit_says("Days without an event") && page_kit_says("\"state\":\"open\""));
    CHECK(test, till_confirm_direct(true));
    CHECK(test, till_month_says("Days without an event", "\"state\":\"till\""));
    CHECK(test, page_kit_says("It was a night") && !page_kit_says("\"name\":\"No event\""));
}

CTEST_SUITE("page_press_till",
            {"open_day_asks_calm_and_marks_till", t_open_day_asks_calm_and_marks_till},
            {"night_answer_moves_day_into_night_questions", t_night_answer_moves_day_into_night_questions},
            {"second_person_meanwhile_refuses_yes", t_second_person_meanwhile_refuses_yes},
            {"non_owner_and_unsigned_are_refused", t_non_owner_and_unsigned_are_refused},
            {"month_page_shows_open_and_till_day", t_month_page_shows_open_and_till_day})
