#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"

enum { MICROS = 1000000, REPLY_ROOM = 256, FRI_DEC_11 = 20798, SAT_MAR_27 = 20904, SAT_OCT_30 = 21121 };

typedef struct door_moment {
    int64_t at_s;
    const char *night;
    bool banned;
} door_moment;

static const door_moment winter[] = {
    {1796983199, "2026-12-10", false}, {1796983200, "2026-12-11", true}, {1797026340, "2026-12-11", true},
    {1797026460, "2026-12-11", true},  {1797069599, "2026-12-11", true}, {1797069600, "2026-12-12", true},
    {1797112740, "2026-12-12", true},  {1797112860, "2026-12-12", true}, {1797155999, "2026-12-12", true},
    {1797156000, "2026-12-13", false},
};
static const door_moment march[] = {
    {1806141599, "2027-03-26", false}, {1806141600, "2027-03-27", true}, {1806184740, "2027-03-27", true},
    {1806184860, "2027-03-27", true},  {1806195599, "2027-03-27", true}, {1806195600, "2027-03-27", true},
    {1806224399, "2027-03-27", true},  {1806224400, "2027-03-28", false},
};
static const door_moment october[] = {
    {1824886799, "2027-10-29", false}, {1824886800, "2027-10-30", true}, {1824929940, "2027-10-30", true},
    {1824930060, "2027-10-30", true},  {1824944399, "2027-10-30", true}, {1824944400, "2027-10-30", true},
    {1824976799, "2027-10-30", true},  {1824976800, "2027-10-31", false},
};

static cases_keep_state keep;
static cases_file_state file;
static char expected[REPLY_ROOM];

static bool ban_for(int32_t from, int32_t until) {
    file_kit_ban ban = {.case_id = 1, .profile = 5, .from = from, .until = until, .outcome = CASES_OUTCOME_BANNED, .scope = CASES_BAN_ALL};
    memset(&keep, 0, sizeof keep);
    memset(&file, 0, sizeof file);
    cases_kit_at(ask_bench_time_us);
    cases_kit_open(&keep, 1, "Case", "");
    file_kit_alias(&file, 5, "guest-a");
    file_kit_role(&file, 1, 5, CASES_ROLE_SUBJECT);
    file_kit_outcome(&file, &ban);
    return ask_bench_reset() && ask_bench_preset(&keep) && ask_bench_preset_file(&file);
}

static bool door_shows(const door_moment *moment, const char *last) {
    if (moment->banned) {
        (void)snprintf(expected, sizeof expected,
                       "- guest-a: banned until the night of %s, included, from every event\nActive bans on the night of %s: 1.\n", last,
                       moment->night);
    } else {
        (void)snprintf(expected, sizeof expected, "No bans are active on the night of %s.\n", moment->night);
    }
    ask_bench_at(moment->at_s * MICROS);
    return ask_bench_answer_is(CASES_TOOL_BANS, ASK_BENCH_OTHER, "{}", expected);
}

static void t_a_ban_holds_from_its_first_noon_to_the_noon_after_its_last(ctest_t *test) {
    CHECK(test, ban_for(FRI_DEC_11, FRI_DEC_11 + 1));
    for (size_t index = 0; index < sizeof winter / sizeof winter[0]; index++) CHECK(test, door_shows(&winter[index], "2026-12-12"));
}

static void t_a_one_night_ban_holds_through_the_night_that_loses_an_hour(ctest_t *test) {
    CHECK(test, ban_for(SAT_MAR_27, SAT_MAR_27));
    for (size_t index = 0; index < sizeof march / sizeof march[0]; index++) CHECK(test, door_shows(&march[index], "2027-03-27"));
}

static void t_a_one_night_ban_holds_through_the_night_that_gains_an_hour(ctest_t *test) {
    CHECK(test, ban_for(SAT_OCT_30, SAT_OCT_30));
    for (size_t index = 0; index < sizeof october / sizeof october[0]; index++) CHECK(test, door_shows(&october[index], "2027-10-30"));
}

CTEST_SUITE("cases_ask_nights",
            {"a_ban_holds_from_its_first_noon_to_the_noon_after_its_last", t_a_ban_holds_from_its_first_noon_to_the_noon_after_its_last},
            {"a_one_night_ban_holds_through_the_night_that_loses_an_hour",
             t_a_one_night_ban_holds_through_the_night_that_loses_an_hour},
            {"a_one_night_ban_holds_through_the_night_that_gains_an_hour",
             t_a_one_night_ban_holds_through_the_night_that_gains_an_hour})
