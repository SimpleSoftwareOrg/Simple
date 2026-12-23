#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "ctest/ctest.h"

enum { BEGUN_LATER_STEPS = 6 };

static void begun_later_postponed(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, club_life_twins_move_by(CLUB_LIFE_THIS_WEEK, CLUB_LIFE_DAY_S) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    club_life_advice_wants(true);
    CHECK(test, club_life_advice_follow_all(BEGUN_LATER_STEPS, false));
    CHECK(test, club_life_begun_settled(1));
    CHECK_EQ_U64(test, club_life_begun_edits(), 1);
}

static bool begun_later_holds_a_change(void) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!club_life_twins_switch(false) || !club_life_twins_rename(CLUB_LIFE_THIS_WEEK)) return false;
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_approve(post);
}

static bool begun_later_is_corrected(void) {
    if (!club_life_twins_switch(true) || !club_life_begun_settled(1) || !club_life_begun_lists_are_clean()) return false;
    return club_life_begun_edits() == 1u && !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK);
}

static void begun_later_waits(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_begun_go_to(CLUB_LIFE_BEGUN_BEFORE_S));
    CHECK(test, begun_later_holds_a_change());
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S) && club_life_begun_lists_are_clean());
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
    CHECK(test, begun_later_is_corrected());
}

static void club_life_begun_later_telegram_postponed_to_tomorrow_is_corrected_once(ctest_t *test) {
    begun_later_postponed(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_begun_later_google_postponed_to_tomorrow_is_corrected_once(ctest_t *test) {
    begun_later_postponed(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_begun_later_telegram_an_approved_change_waits_over_the_start(ctest_t *test) {
    begun_later_waits(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_begun_later_google_an_approved_change_waits_over_the_start(ctest_t *test) {
    begun_later_waits(test, CLUB_LIFE_TWINS_GOOGLE);
}

CTEST_SUITE("club_life_begun_later",
            {"telegram_postponed_to_tomorrow_is_corrected_once", club_life_begun_later_telegram_postponed_to_tomorrow_is_corrected_once},
            {"google_postponed_to_tomorrow_is_corrected_once", club_life_begun_later_google_postponed_to_tomorrow_is_corrected_once},
            {"telegram_an_approved_change_waits_over_the_start", club_life_begun_later_telegram_an_approved_change_waits_over_the_start},
            {"google_an_approved_change_waits_over_the_start", club_life_begun_later_google_an_approved_change_waits_over_the_start})
