#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { AGAIN_SETTLE_S = 300, AGAIN_LONG_S = 2700, AGAIN_DAYS = 3, AGAIN_MANY = 1000 };

typedef enum again_trouble { AGAIN_NONE, AGAIN_NOT_REACHED, AGAIN_UNAVAILABLE, AGAIN_LOST_SEND } again_trouble;

typedef struct again_case {
    uint8_t channel;
    again_trouble trouble;
} again_case;

static bool again_days(uint32_t days) {
    for (uint32_t day = 0; day < days; day++) {
        if (!club_life_twins_quiet(CLUB_LIFE_DAY_S)) return false;
    }
    return club_life_pass(AGAIN_LONG_S);
}

static bool again_lose_another(void) {
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.lose_posts = 1;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    return club_life_twins_plan(CLUB_LIFE_LAST_WEEK) && club_life_pass(AGAIN_LONG_S) &&
           club_life_twins_show(CLUB_LIFE_LAST_WEEK, "state=waits_person");
}

static bool again_make(again_trouble trouble) {
    if (trouble == AGAIN_LOST_SEND) return again_lose_another();
    if (trouble == AGAIN_NOT_REACHED) {
        club_life_google.not_reached = AGAIN_MANY;
        club_life_facebook.not_reached = AGAIN_MANY;
    }
    if (trouble == AGAIN_UNAVAILABLE) club_life_google.refuse_status = 503;
    return again_days(1);
}

static void again_run(ctest_t *test, const again_case *story) {
    CHECK(test, club_life_twins_open(story->channel) && club_life_twins_plan(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_pass(AGAIN_SETTLE_S) && club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    CHECK(test, again_make(story->trouble));
    club_life_twins_well();
    club_life_twins_by_hand(CLUB_LIFE_THIS_WEEK);
    CHECK(test, again_days(AGAIN_DAYS));
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
}

static void club_life_again_google_a_post_that_is_gone_is_told(ctest_t *test) {
    static const again_case story = {CLUB_LIFE_TWINS_GOOGLE, AGAIN_NONE};
    again_run(test, &story);
}

static void club_life_again_google_told_also_after_looks_that_reached_nobody(ctest_t *test) {
    static const again_case story = {CLUB_LIFE_TWINS_GOOGLE, AGAIN_NOT_REACHED};
    again_run(test, &story);
}

static void club_life_again_google_told_also_after_looks_that_were_refused(ctest_t *test) {
    static const again_case story = {CLUB_LIFE_TWINS_GOOGLE, AGAIN_UNAVAILABLE};
    again_run(test, &story);
}

static void club_life_again_facebook_a_post_that_is_gone_is_told(ctest_t *test) {
    static const again_case story = {CLUB_LIFE_TWINS_FACEBOOK, AGAIN_NONE};
    again_run(test, &story);
}

static void club_life_again_facebook_told_also_after_looks_that_reached_nobody(ctest_t *test) {
    static const again_case story = {CLUB_LIFE_TWINS_FACEBOOK, AGAIN_NOT_REACHED};
    again_run(test, &story);
}

static void club_life_again_google_told_also_after_a_send_that_was_never_found(ctest_t *test) {
    static const again_case story = {CLUB_LIFE_TWINS_GOOGLE, AGAIN_LOST_SEND};
    again_run(test, &story);
}

static void club_life_again_facebook_told_also_after_a_send_that_was_never_found(ctest_t *test) {
    static const again_case story = {CLUB_LIFE_TWINS_FACEBOOK, AGAIN_LOST_SEND};
    again_run(test, &story);
}

CTEST_SUITE("club_life_look_again",
            {"google_a_post_that_is_gone_is_told", club_life_again_google_a_post_that_is_gone_is_told},
            {"google_told_also_after_looks_that_reached_nobody", club_life_again_google_told_also_after_looks_that_reached_nobody},
            {"google_told_also_after_looks_that_were_refused", club_life_again_google_told_also_after_looks_that_were_refused},
            {"facebook_a_post_that_is_gone_is_told", club_life_again_facebook_a_post_that_is_gone_is_told},
            {"facebook_told_also_after_looks_that_reached_nobody", club_life_again_facebook_told_also_after_looks_that_reached_nobody},
            {"google_told_also_after_a_send_that_was_never_found", club_life_again_google_told_also_after_a_send_that_was_never_found},
            {"facebook_told_also_after_a_send_that_was_never_found", club_life_again_facebook_told_also_after_a_send_that_was_never_found})
