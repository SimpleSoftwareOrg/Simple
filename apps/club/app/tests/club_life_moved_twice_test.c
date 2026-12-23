#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static char moved_twice_post[CLUB_LIFE_POST_CHARS];

static bool moved_twice_renamed(uint8_t channel) {
    if (!club_life_begun_live(channel) || !club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S)) return false;
    if (!club_life_twins_id(CLUB_LIFE_THIS_WEEK, moved_twice_post) || !club_life_twins_switch(false)) return false;
    return club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static bool moved_twice_approved_and_moved(void) {
    if (!club_life_approve(moved_twice_post) || !club_life_pass(CLUB_LIFE_TWINS_SOON_S)) return false;
    if (!club_life_twins_move(CLUB_LIFE_THIS_WEEK) || !club_life_pass(CLUB_LIFE_TWINS_SOON_S)) return false;
    return club_life_twins_switch(true) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S);
}

static bool moved_twice_followed(void) {
    club_life_advice_wants(true);
    if (!club_life_advice_names(CLUB_LIFE_THIS_WEEK) || !club_life_begun_lists_are_clean()) return false;
    return club_life_advice_follow_all(6, false) && club_life_begun_settled(1) && club_life_begun_lists_are_clean();
}

static void moved_twice_begun(ctest_t *test, uint8_t channel) {
    CHECK(test, moved_twice_renamed(channel));
    CHECK(test, moved_twice_approved_and_moved());
    CHECK(test, moved_twice_followed());
    CHECK_EQ_U64(test, club_life_begun_edits(), 1);
    CHECK(test, !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static void club_life_moved_twice_telegram(ctest_t *test) { moved_twice_begun(test, CLUB_LIFE_TWINS_TELEGRAM); }
static void club_life_moved_twice_google(ctest_t *test) { moved_twice_begun(test, CLUB_LIFE_TWINS_GOOGLE); }

CTEST_SUITE("club_life_moved_twice", {"telegram", club_life_moved_twice_telegram}, {"google", club_life_moved_twice_google})
