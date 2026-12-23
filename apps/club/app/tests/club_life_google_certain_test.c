#include <string.h>

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum {
    CERTAIN_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE,
    CERTAIN_CALLS = 14,
    CERTAIN_ROUND_S = 2 * 3600, CERTAIN_LEAD_S = 120,
    CERTAIN_STEP_S = 60,
    CERTAIN_STEPS = 1000
};

static const char certain_post[] = "a499e880799111b30ed3336c57eb22ac";
static const char certain_show[] = "\"action\":\"show\",\"post_id\":\"a499e880799111b30ed3336c57eb22ac\"";
static const char certain_words[] = "gone, the service no longer has the post";
static const char plain_words[] = "gone, the message is no longer on the channel";

static void certain_setup(ctest_t *test) {
    CHECK(test, club_life_start(CERTAIN_HAS));
    for (uint32_t number = 0; number < CERTAIN_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_google_setup());
    CHECK(test, club_life_call("posting", "\"action\":\"rule_set\",\"kind\":\"week_batch_remove\",\"channel\":3"));
    club_order_world_picture(1, "night.jpg");
    club_order_world_set(1, 0, "published");
    CHECK(test, club_life_call("sync", "\"action\":\"run\"") && club_life_pass(60));
}

static void certain_stays_gone(ctest_t *test) {
    CHECK(test, club_life_told(certain_show, certain_words));
    CHECK(test, !club_life_told(certain_show, "state=live"));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "kind=post_gone"));
    CHECK_EQ_U64(test, club_life_google.lists, 1);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, club_life_google.deletes, 0);
    CHECK_EQ_U64(test, club_life_google.edits, 0);
}

static void certain_live(ctest_t *test) {
    certain_setup(test);
    CHECK(test, club_life_approve(certain_post));
    CHECK(test, club_life_schedule(certain_post, CERTAIN_LEAD_S));
    CHECK(test, club_life_pass(CERTAIN_LEAD_S + 30u));
    CHECK(test, club_life_told(certain_show, "state=live"));
}

static void certain_ends(ctest_t *test, const char *words, uint32_t lists) {
    CHECK(test, club_life_pass(3u * CLUB_LIFE_DAY_S));
    CHECK(test, club_life_told(certain_show, words));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "kind=post_gone"));
    CHECK_EQ_U64(test, club_life_google.lists, lists);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, club_life_google.deletes, 0);
    CHECK_EQ_U64(test, club_life_google.edits, 0);
}

static void club_life_google_certain_a_post_taken_down_is_said_to_be_gone(ctest_t *test) {
    certain_live(test);
    club_life_google.made[0].gone = true;
    certain_ends(test, certain_words, 1);
    CHECK(test, club_life_restart(CERTAIN_HAS));
    CHECK(test, club_life_told(certain_show, certain_words));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void club_life_google_certain_a_changed_event_sends_nothing_by_itself(ctest_t *test) {
    certain_live(test);
    club_life_google.made[0].gone = true;
    certain_ends(test, certain_words, 1);
    club_order_world_name(1, "Another name");
    club_order_world_set(1, 1, "published");
    CHECK(test, club_life_call("sync", "\"action\":\"run\""));
    CHECK(test, club_life_pass(CERTAIN_ROUND_S));
    certain_stays_gone(test);
}

static void club_life_google_certain_a_restart_between_the_two_answers(ctest_t *test) {
    uint32_t before;
    certain_live(test);
    before = club_life_google.others;
    club_life_google.made[0].gone = true;
    for (uint32_t step = 0; step < CERTAIN_STEPS && club_life_google.others == before; step++) {
        CHECK(test, club_life_pass(CERTAIN_STEP_S));
    }
    CHECK_EQ_U64(test, club_life_google.others, before + 1u);
    CHECK(test, club_life_restart(CERTAIN_HAS));
    certain_ends(test, certain_words, 1);
}

static void club_life_google_certain_a_post_still_listed_stays_live(ctest_t *test) {
    certain_live(test);
    club_life_google.hides_by_name = true;
    CHECK(test, club_life_pass(CLUB_LIFE_DAY_S / 3u));
    CHECK(test, club_life_told(certain_show, "state=live"));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
    CHECK(test, club_life_google.lists >= 1u);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void club_life_google_certain_a_list_that_fails_says_only_not_found(ctest_t *test) {
    certain_live(test);
    club_life_google.made[0].gone = true;
    club_life_google.list_status = 503;
    certain_ends(test, plain_words, 1);
}

CTEST_SUITE("club_life_google_certain",
            {"a_post_taken_down_is_said_to_be_gone", club_life_google_certain_a_post_taken_down_is_said_to_be_gone},
            {"a_changed_event_sends_nothing_by_itself", club_life_google_certain_a_changed_event_sends_nothing_by_itself},
            {"a_restart_between_the_two_answers", club_life_google_certain_a_restart_between_the_two_answers},
            {"a_post_still_listed_stays_live", club_life_google_certain_a_post_still_listed_stays_live},
            {"a_list_that_fails_says_only_not_found", club_life_google_certain_a_list_that_fails_says_only_not_found})
