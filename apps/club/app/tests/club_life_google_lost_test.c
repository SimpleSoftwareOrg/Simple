#include <string.h>

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum {
    LOST_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE,
    LOST_CALLS = 14,
    LOST_LEAD_S = 120,
    LOST_LOOKS = 5
};

static const char lost_post_1[] = "a499e880799111b30ed3336c57eb22ac";
static const char lost_show[] = "\"action\":\"show\",\"post_id\":\"a499e880799111b30ed3336c57eb22ac\"";

static void lost_open(ctest_t *test) {
    CHECK(test, club_life_start(LOST_HAS));
    for (uint32_t number = 0; number < LOST_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_google_setup());
    CHECK(test, club_life_call("posting", "\"action\":\"rule_set\",\"kind\":\"week_batch_remove\",\"channel\":3"));
    club_order_world_picture(1, "night.jpg");
    club_order_world_set(1, 0, "published");
    CHECK(test, club_life_call("sync", "\"action\":\"run\"") && club_life_pass(60));
    club_life_google.lose_posts = 1;
}

static void lost_send(ctest_t *test) {
    CHECK(test, club_life_approve(lost_post_1));
    CHECK(test, club_life_schedule(lost_post_1, LOST_LEAD_S));
    CHECK(test, club_life_pass(LOST_LEAD_S + 30u));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void lost_ends(ctest_t *test, const char *state) {
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK(test, club_life_told(lost_show, state));
}

static void club_life_google_lost_a_listed_post_is_found_and_not_sent_again(ctest_t *test) {
    lost_open(test);
    lost_send(test);
    lost_ends(test, "state=live");
}

static void club_life_google_lost_an_error_answer_after_the_post_is_made_is_the_same(ctest_t *test) {
    lost_open(test);
    club_life_google.lost_status = 503;
    lost_send(test);
    lost_ends(test, "state=live");
}

static void club_life_google_lost_a_post_that_is_listed_late_is_found(ctest_t *test) {
    lost_open(test);
    club_life_google.late_looks = LOST_LOOKS - 1u;
    lost_send(test);
    lost_ends(test, "state=live");
}

static void club_life_google_lost_a_post_that_is_never_listed_waits_for_a_person(ctest_t *test) {
    lost_open(test);
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    lost_send(test);
    lost_ends(test, "state=waits_person");
    CHECK(test, club_life_restart(LOST_HAS));
    lost_ends(test, "state=waits_person");
}

static void club_life_google_lost_a_restart_between_the_looks_changes_nothing(ctest_t *test) {
    lost_open(test);
    club_life_google.late_looks = 1;
    lost_send(test);
    CHECK(test, club_life_restart(LOST_HAS));
    lost_ends(test, "state=live");
}

static void lost_foreign(ctest_t *test, const char *rows) {
    lost_open(test);
    club_life_google.foreign = rows;
    lost_send(test);
    lost_ends(test, "state=live");
}

static void club_life_google_lost_posts_of_others_change_nothing(ctest_t *test) {
    lost_foreign(test,
                 "{\"name\":\"accounts/100001/locations/200002/localPosts/old1\",\"state\":\"SCHEDULED\",\"topicType\":\"EVENT\"},"
                 "{\"name\":\"accounts/100001/locations/200002/localPosts/old2\",\"state\":\"RECURRING\",\"topicType\":\"OFFER\"},"
                 "{\"name\":\"accounts/100001/locations/200002/localPosts/old3\",\"state\":\"BRAND_NEW\",\"event\":7}");
}

static void lost_live(ctest_t *test) {
    lost_open(test);
    club_life_google.lose_posts = 0;
    lost_send(test);
    lost_ends(test, "state=live");
}

static void club_life_google_lost_a_live_post_is_not_told_as_gone(ctest_t *test) {
    lost_live(test);
    CHECK(test, club_life_pass(2u * CLUB_LIFE_DAY_S));
    CHECK(test, club_life_google.others >= 2u);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
    lost_ends(test, "state=live");
}

static void club_life_google_lost_a_live_post_that_is_deleted_is_told(ctest_t *test) {
    lost_live(test);
    club_life_google.made[0].gone = true;
    CHECK(test, club_life_pass(CLUB_LIFE_DAY_S));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "kind=post_gone"));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, club_life_google.deletes, 0);
}

CTEST_SUITE("club_life_google_lost",
            {"a_listed_post_is_found_and_not_sent_again", club_life_google_lost_a_listed_post_is_found_and_not_sent_again},
            {"an_error_answer_after_the_post_is_made_is_the_same",
             club_life_google_lost_an_error_answer_after_the_post_is_made_is_the_same},
            {"a_post_that_is_listed_late_is_found", club_life_google_lost_a_post_that_is_listed_late_is_found},
            {"a_post_that_is_never_listed_waits_for_a_person", club_life_google_lost_a_post_that_is_never_listed_waits_for_a_person},
            {"a_restart_between_the_looks_changes_nothing", club_life_google_lost_a_restart_between_the_looks_changes_nothing},
            {"posts_of_others_change_nothing", club_life_google_lost_posts_of_others_change_nothing},
            {"a_live_post_is_not_told_as_gone", club_life_google_lost_a_live_post_is_not_told_as_gone},
            {"a_live_post_that_is_deleted_is_told", club_life_google_lost_a_live_post_that_is_deleted_is_told})
