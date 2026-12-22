#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static const char *club_life_update_or(const club_life_row *row, const char *advice) {
    const char *fault = club_life_play(row);
    if (fault[0] != '\0') (void)fprintf(stderr, "%s\n%s\n", fault, advice);
    return fault;
}

static void club_life_update_the_new_version_starts_on_the_old_log(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_update_or(&(club_life_row){{AN_UPDATE}},
                                           "Log older than the live version? Renew it: tests/before/README.md"), "");
}

static void club_life_update_and_a_crash(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_update_or(&(club_life_row){{AN_UPDATE, CRASH, QUIET_HOUR}},
                                           "Log older than the live version? Renew it: tests/before/README.md"), "");
}

static void club_life_update_and_a_missing_key(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_update_or(&(club_life_row){{AN_UPDATE, KEY_GONE, POST_NOW, KEY_BACK}},
                                           "Log older than the live version? Renew it: tests/before/README.md"), "");
}

static void club_life_update_and_a_quiet_day(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_update_or(&(club_life_row){{AN_UPDATE, QUIET_DAY}},
                                           "Log older than the live version? Renew it: tests/before/README.md"), "");
}

CTEST_SUITE("club_life_update",
            {"the_new_version_starts_on_the_old_log", club_life_update_the_new_version_starts_on_the_old_log},
            {"and_a_crash", club_life_update_and_a_crash},
            {"and_a_missing_key", club_life_update_and_a_missing_key},
            {"and_a_quiet_day", club_life_update_and_a_quiet_day})
