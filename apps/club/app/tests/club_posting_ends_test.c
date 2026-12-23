#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"

enum { CLUB_ENDS_DUE_S = 600, CLUB_ENDS_WAIT_S = 900 };

static const char club_ends_words[] = "message text is empty";
static const char club_ends_do[] = "withdraw it, call edit, approve it and schedule it again; or only withdraw it";
static char club_ends_post[CLUB_LIFE_POST_CHARS];

static void club_ends_open(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_switch(true));
    CHECK(test, club_life_compose("ends-test", CLUB_LIFE_DAY_S, club_ends_post));
    CHECK(test, club_life_approve(club_ends_post));
    CHECK(test, club_life_schedule(club_ends_post, CLUB_ENDS_DUE_S));
}

static bool club_ends_says(const char *words) {
    return strstr(club_life_reply(), words) != NULL;
}

static bool club_ends_edit(void) {
    char arguments[256];
    (void)snprintf(arguments, sizeof arguments,
                   "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"A better message\"", club_ends_post);
    return club_life_call("posting", arguments);
}

static void club_ends_refuse(ctest_t *test) {
    club_ends_open(test);
    club_life_telegram.side = CLUB_LIFE_SIDE_BAD_TEXT;
    CHECK(test, club_life_pass(CLUB_ENDS_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
}

static void club_ends_alert_says_it(ctest_t *test) {
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 1 "));
    CHECK(test, club_ends_says("alert kind=post_failed "));
    CHECK(test, club_ends_says(club_ends_words));
    CHECK(test, club_ends_says(" planned="));
    CHECK(test, club_ends_says(" action=withdraw post_id="));
    CHECK(test, club_ends_says(club_ends_do));
}

static void club_ends_show_says_it(ctest_t *test) {
    CHECK(test, club_life_show(club_ends_post));
    CHECK(test, club_ends_says("state: failed, "));
    CHECK(test, club_ends_says("not sent, it was planned for "));
    CHECK(test, club_ends_says(club_ends_do));
    CHECK(test, club_ends_says(club_ends_words));
}

static void club_ends_t_a_refused_post_says_the_same_everywhere(ctest_t *test) {
    club_ends_refuse(test);
    club_ends_alert_says_it(test);
    club_ends_show_says_it(test);
    CHECK(test, club_life_told("\"action\":\"waiting\"", "state=failed action=show"));
    CHECK(test, club_life_told("\"action\":\"waiting_all\"", "posts_failed count=1 "));
    CHECK(test, club_life_told("\"action\":\"status\",\"channel\":10",
                               "fail_class=content_refused fail_reason=refused fail_status=400"));
}

static void club_ends_t_the_way_to_change_it_works(ctest_t *test) {
    club_ends_refuse(test);
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    CHECK(test, club_life_withdraw(club_ends_post));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
    CHECK(test, club_ends_edit());
    CHECK(test, club_life_approve(club_ends_post));
    CHECK(test, club_life_schedule(club_ends_post, CLUB_ENDS_DUE_S));
    CHECK(test, club_life_pass(CLUB_ENDS_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 2u);
    CHECK(test, strstr(club_life_telegram.body, "A better message") != NULL);
    CHECK(test, club_life_show(club_ends_post) && club_ends_says("state: live"));
}

static void club_ends_t_a_new_time_alone_is_refused_and_the_alert_stays(ctest_t *test) {
    club_ends_refuse(test);
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    CHECK(test, !club_life_schedule(club_ends_post, CLUB_ENDS_DUE_S));
    CHECK(test, club_ends_says("Nothing changed: this post was already handed over for sending on "));
    CHECK(test, club_life_pass(CLUB_ENDS_WAIT_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alert kind=post_failed "));
}

CTEST_SUITE("club_posting_ends",
            {"a_refused_post_says_the_same_everywhere", club_ends_t_a_refused_post_says_the_same_everywhere},
            {"the_way_to_change_it_works", club_ends_t_the_way_to_change_it_works},
            {"a_new_time_alone_is_refused_and_the_alert_stays",
             club_ends_t_a_new_time_alone_is_refused_and_the_alert_stays})
