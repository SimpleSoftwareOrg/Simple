#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/tests/pursebook_kit.h"

enum { UNKNOWN = 99 };

static void refused(ctest_t *test, pursebook_rc answer, pursebook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, pursebook_kit_unchanged());
}

static void t_two_runs_cannot_reserve_the_same_money(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600), PURSEBOOK_APPLIED);
    pursebook_kit_remember();
    refused(test, pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 401), PURSEBOOK_NO_ROOM);
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 400), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).reserved, KIT_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_OPEN);
    pursebook_kit_remember();
    refused(test, pursebook_kit_reserve(KIT_RUN + 2, KIT_KEY, 1), PURSEBOOK_NO_ROOM);
}

static void t_used_money_is_not_reserved_again(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 1, 250), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 250);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).reserved, 350);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 400);
    CHECK_EQ_U64(test, pursebook_kit_end(KIT_RUN), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).reserved, 0);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 750);
}

static void t_a_run_reserves_and_ends_once(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    pursebook_kit_remember();
    refused(test, pursebook_kit_reserve(KIT_RUN, KIT_KEY, 1), PURSEBOOK_RUN_KNOWN);
    CHECK_EQ_U64(test, pursebook_kit_end(KIT_RUN), PURSEBOOK_APPLIED);
    pursebook_kit_remember();
    refused(test, pursebook_kit_end(KIT_RUN), PURSEBOOK_RUN_ENDED);
    refused(test, pursebook_kit_reserve(KIT_RUN, KIT_KEY, 1), PURSEBOOK_RUN_KNOWN);
}

static void t_what_is_missing_or_unknown_is_refused(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    pursebook_kit_remember();
    refused(test, pursebook_kit_reserve(0, KIT_KEY, 1), PURSEBOOK_INCOMPLETE);
    refused(test, pursebook_kit_reserve(KIT_RUN, KIT_KEY, 0), PURSEBOOK_INCOMPLETE);
    refused(test, pursebook_kit_reserve(KIT_RUN, UNKNOWN, 1), PURSEBOOK_NO_SUCH_PURSE);
    refused(test, pursebook_kit_reserve(KIT_RUN, KIT_KEY, UINT64_MAX), PURSEBOOK_NO_ROOM);
    refused(test, pursebook_kit_use(KIT_RUN, 1, 1), PURSEBOOK_NO_SUCH_RUN);
    refused(test, pursebook_kit_use(0, 1, 1), PURSEBOOK_NO_SUCH_RUN);
    refused(test, pursebook_kit_end(KIT_RUN), PURSEBOOK_NO_SUCH_RUN);
    refused(test, pursebook_kit_end(0), PURSEBOOK_NO_SUCH_RUN);
}

static void t_64_runs_are_live_and_the_first_ended_goes(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    for (uint64_t run = 1; run <= PURSEBOOK_RUN_ROWS; run++) {
        CHECK_EQ_U64(test, pursebook_kit_reserve(run, KIT_KEY, 1), PURSEBOOK_APPLIED);
        if (run % PURSEBOOK_LIVE_MOST != 0) continue;
        pursebook_kit_remember();
        refused(test, pursebook_kit_reserve(run + 1, KIT_KEY, 1), PURSEBOOK_RUNS_FULL);
        for (uint64_t back = 0; back < PURSEBOOK_LIVE_MOST; back++) (void)pursebook_kit_end(run - back);
    }
    CHECK_EQ_U64(test, pursebook_kit_reserve(PURSEBOOK_RUN_ROWS + 1, KIT_KEY, 1), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_end(PURSEBOOK_LIVE_MOST), PURSEBOOK_NO_SUCH_RUN);
    for (uint64_t run = 1; run <= PURSEBOOK_RUN_ROWS; run++) {
        if (run != PURSEBOOK_LIVE_MOST) CHECK_EQ_U64(test, pursebook_kit_end(run), PURSEBOOK_RUN_ENDED);
    }
}

CTEST_SUITE("pursebook_reserve",
            {"two_runs_cannot_reserve_the_same_money", t_two_runs_cannot_reserve_the_same_money},
            {"used_money_is_not_reserved_again", t_used_money_is_not_reserved_again},
            {"a_run_reserves_and_ends_once", t_a_run_reserves_and_ends_once},
            {"what_is_missing_or_unknown_is_refused", t_what_is_missing_or_unknown_is_refused},
            {"64_runs_are_live_and_the_first_ended_goes", t_64_runs_are_live_and_the_first_ended_goes})
