#include <stdbool.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"

static bool club_income_set(const char *figures) {
    char arguments[256] = "\"action\":\"set_income\",";
    strncat(arguments, figures, sizeof arguments - strlen(arguments) - 1u);
    return club_life_call("money", arguments);
}

static bool club_income_says(const char *words) {
    return strstr(club_life_reply(), words) != NULL;
}

static bool club_income_answers(const char *first) {
    return club_income_says(first) && club_income_says("Income of night 2026-03-14 (Saturday): 980.00 EUR = bar 700.00, "
                                                       "door 280.00, visitors 120, gross (VAT included).");
}

static bool club_income_read(const char *arguments, const char *words) {
    return club_life_call("money", arguments) && club_income_says(words);
}

static void club_income_check_read(ctest_t *test) {
    CHECK(test, club_income_read("\"action\":\"get\",\"date\":\"2026-03-14\"", "bar 700.00, door 280.00.\\u000aVisitors 120."));
    CHECK(test, club_income_read("\"action\":\"list\",\"from_date\":\"2026-03-14\",\"to_date\":\"2026-03-15\"",
                                 "door 280.00, visitors 120"));
}

static void club_income_t_a_past_night_is_set_corrected_and_kept_over_a_restart(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    CHECK(test, club_income_set("\"date\":\"2026-03-14\",\"bar\":650,\"door\":280,\"visitors\":110"));
    CHECK(test, club_income_says("Set.\\u000aIncome of night 2026-03-14 (Saturday): 930.00 EUR"));
    CHECK(test, club_income_set("\"date\":\"2026-03-14\",\"bar\":700,\"door\":280,\"visitors\":120"));
    CHECK(test, club_income_answers("Set; before it was bar 650.00, door 280.00, visitors 110.\\u000a"));
    CHECK(test, club_income_set("\"date\":\"2026-03-14\",\"bar\":700,\"door\":280"));
    CHECK(test, club_income_answers("Unchanged.\\u000a"));
    club_income_check_read(test);
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_NOTHING));
    club_income_check_read(test);
    CHECK(test, club_sim_stopped());
}

static void club_income_t_a_night_that_is_not_over_is_refused(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    CHECK(test, !club_income_set("\"date\":\"2040-03-14\",\"bar\":700,\"door\":280"));
    CHECK(test, club_income_says("Refused: the night of 2040-03-14 is not over;"));
    CHECK(test, !club_income_set("\"date\":\"2026-03-14\",\"bar\":700"));
    CHECK(test, club_income_says("door: required."));
    CHECK(test, club_income_read("\"action\":\"get\",\"date\":\"2026-03-14\"", "No income recorded."));
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_money_income",
            {"a_past_night_is_set_corrected_and_kept_over_a_restart",
             club_income_t_a_past_night_is_set_corrected_and_kept_over_a_restart},
            {"a_night_that_is_not_over_is_refused", club_income_t_a_night_that_is_not_over_is_refused})
