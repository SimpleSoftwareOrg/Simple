#include <string.h>

#include "apps/club/app/tests/club_life_certain.h"
#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum {
    CERTAIN_ROUND_S = 2 * 3600,
    CERTAIN_STEP_S = 60, CERTAIN_WATCH_S = 12 * 3600,
    CERTAIN_STEPS = 1000
};

static const char certain_words[] = "gone, the service no longer has the post";
static const char plain_words[] = "gone, the message is no longer on the channel";

static void certain_stays_gone(ctest_t *test) {
    CHECK(test, club_life_told(club_life_certain_show, certain_words));
    CHECK(test, !club_life_told(club_life_certain_show, "state=live"));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "kind=post_gone"));
    CHECK_EQ_U64(test, club_life_google.lists, 1);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, club_life_google.deletes, 0);
    CHECK_EQ_U64(test, club_life_google.edits, 0);
}

static void certain_ends(ctest_t *test, const char *words, uint32_t lists) {
    CHECK(test, club_life_pass(CERTAIN_WATCH_S));
    CHECK(test, club_life_told(club_life_certain_show, words));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "kind=post_gone"));
    CHECK_EQ_U64(test, club_life_google.lists, lists);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, club_life_google.deletes, 0);
    CHECK_EQ_U64(test, club_life_google.edits, 0);
}

static void club_life_google_certain_a_changed_event_sends_nothing_by_itself(ctest_t *test) {
    CHECK(test, club_life_certain_live());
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
    CHECK(test, club_life_certain_live());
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
    CHECK(test, club_life_certain_live());
    club_life_google.hides_by_name = true;
    CHECK(test, club_life_pass(CLUB_LIFE_DAY_S / 3u));
    CHECK(test, club_life_told(club_life_certain_show, "state=live"));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
    CHECK(test, club_life_google.lists >= 1u);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void club_life_google_certain_a_list_that_fails_says_only_not_found(ctest_t *test) {
    CHECK(test, club_life_certain_live());
    club_life_google.made[0].gone = true;
    club_life_google.list_status = 503;
    certain_ends(test, plain_words, 1);
}

CTEST_SUITE("club_life_google_certain",
            {"a_changed_event_sends_nothing_by_itself", club_life_google_certain_a_changed_event_sends_nothing_by_itself},
            {"a_restart_between_the_two_answers", club_life_google_certain_a_restart_between_the_two_answers},
            {"a_post_still_listed_stays_live", club_life_google_certain_a_post_still_listed_stays_live},
            {"a_list_that_fails_says_only_not_found", club_life_google_certain_a_list_that_fails_says_only_not_found})
