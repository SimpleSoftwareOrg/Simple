#include <string.h>

#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { LOOK_MINUTES_S = 240, LOOK_ALL = 1000, LOOK_SHORT_S = 5, LOOK_LONG_S = 360, LOOK_BETWEEN_S = 30 };

static void look_open(ctest_t *test) {
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_GOOGLE) && club_life_twins_last_week());
}

static void look_sent(ctest_t *test) {
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(LOOK_MINUTES_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
}

static void look_only_one(ctest_t *test, const char *state) {
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_google.posts, 2);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, state));
}

static void club_life_google_look_a_live_post_stays_live(ctest_t *test) {
    look_open(test);
    look_sent(test);
    look_only_one(test, "state=live");
    CHECK(test, club_life_twins_quiet(CLUB_LIFE_DAY_S) && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "kind=post_gone"), 0);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "action=withdraw"), 0);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "confirmed=1"));
}

static void look_late(ctest_t *test, uint32_t looks, uint32_t behind_s) {
    look_open(test);
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = looks;
    club_life_google.behind_s = behind_s;
    look_sent(test);
}

static void club_life_google_look_a_post_listed_minutes_later_is_found(ctest_t *test) {
    look_late(test, 2, 0);
    look_only_one(test, "state=live");
}

static void club_life_google_look_a_clock_five_seconds_behind_is_found(ctest_t *test) {
    look_late(test, 0, LOOK_SHORT_S);
    look_only_one(test, "state=live");
}

static void club_life_google_look_a_clock_six_minutes_behind_asks_a_person(ctest_t *test) {
    look_late(test, 0, LOOK_LONG_S);
    look_only_one(test, "state=waits_person");
}

static void club_life_google_look_a_post_never_listed_asks_a_person(ctest_t *test) {
    look_late(test, LOOK_ALL, 0);
    look_only_one(test, "state=waits_person");
}

static void look_unanswered(ctest_t *test) {
    look_sent(test);
    look_only_one(test, "state=live");
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static void club_life_google_look_an_error_after_the_post_was_made(ctest_t *test) {
    look_open(test);
    club_life_google.lose_posts = 1;
    club_life_google.lost_status = 503;
    look_unanswered(test);
}

static void club_life_google_look_a_lost_answer(ctest_t *test) {
    look_open(test);
    club_life_google.lose_posts = 1;
    look_unanswered(test);
}

static void club_life_google_look_an_answer_cut_in_the_middle(ctest_t *test) {
    look_open(test);
    club_life_google.cut_answers = 1;
    look_unanswered(test);
}

static void club_life_google_look_a_side_that_is_down_asks_a_person(ctest_t *test) {
    look_open(test);
    club_life_google.refuse_status = 503;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(LOOK_MINUTES_S));
    club_life_twins_well();
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=waits_person"));
}

static void club_life_google_look_the_twin_is_not_taken_for_a_post_that_failed(ctest_t *test) {
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_GOOGLE));
    club_life_google.refuse_status = 503;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_LAST_WEEK));
    CHECK(test, club_life_twins_plan_in(CLUB_LIFE_THIS_WEEK, CLUB_LIFE_TWINS_SOON_S + LOOK_BETWEEN_S));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S + LOOK_BETWEEN_S / 2u));
    CHECK_EQ_U64(test, club_life_google.refused, 1);
    club_life_twins_well();
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    CHECK(test, club_life_twins_show(CLUB_LIFE_LAST_WEEK, "state=waits_person"));
}

CTEST_SUITE("club_life_google_look",
            {"a_live_post_stays_live", club_life_google_look_a_live_post_stays_live},
            {"a_post_listed_minutes_later_is_found", club_life_google_look_a_post_listed_minutes_later_is_found},
            {"a_clock_five_seconds_behind_is_found", club_life_google_look_a_clock_five_seconds_behind_is_found},
            {"a_clock_six_minutes_behind_asks_a_person", club_life_google_look_a_clock_six_minutes_behind_asks_a_person},
            {"a_post_never_listed_asks_a_person", club_life_google_look_a_post_never_listed_asks_a_person},
            {"an_error_after_the_post_was_made", club_life_google_look_an_error_after_the_post_was_made},
            {"a_lost_answer", club_life_google_look_a_lost_answer},
            {"an_answer_cut_in_the_middle", club_life_google_look_an_answer_cut_in_the_middle},
            {"a_side_that_is_down_asks_a_person", club_life_google_look_a_side_that_is_down_asks_a_person},
            {"the_twin_is_not_taken_for_a_post_that_failed", club_life_google_look_the_twin_is_not_taken_for_a_post_that_failed})
