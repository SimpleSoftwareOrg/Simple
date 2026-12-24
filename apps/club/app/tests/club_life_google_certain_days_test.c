#include "apps/club/app/tests/club_life_certain.h"
#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"

enum {
    CERTAIN_FIRST_S = 12 * 3600,
    CERTAIN_JUMP_MS = 6 * 3600 * 1000,
    CERTAIN_JUMPS = 10,
    CERTAIN_AFTER_JUMP_S = 60
};

static const char certain_days_words[] = "gone, the service no longer has the post";

static void certain_days_pass(ctest_t *test) {
    CHECK(test, club_life_pass(CERTAIN_FIRST_S));
    for (uint32_t jump = 0; jump < CERTAIN_JUMPS; jump++) {
        hostsim_advance(&club_sim_host, CERTAIN_JUMP_MS);
        CHECK(test, club_life_pass(CERTAIN_AFTER_JUMP_S));
    }
}

static void club_life_google_certain_three_days_after_it_nothing_more_is_sent(ctest_t *test) {
    CHECK(test, club_life_certain_live());
    club_life_google.made[0].gone = true;
    certain_days_pass(test);
    CHECK(test, club_life_told(club_life_certain_show, certain_days_words));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "kind=post_gone"));
    CHECK_EQ_U64(test, club_life_google.lists, 1);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, club_life_google.deletes, 0);
    CHECK_EQ_U64(test, club_life_google.edits, 0);
    CHECK(test, club_life_restart(CERTAIN_HAS));
    CHECK(test, club_life_told(club_life_certain_show, certain_days_words));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

CTEST_SUITE("club_life_google_certain_days",
            {"three_days_after_it_nothing_more_is_sent", club_life_google_certain_three_days_after_it_nothing_more_is_sent})
