#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_day.h"
#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_shadow.h"
#include "ctest/ctest.h"

enum { ON_FIRST_UPCOMING = 8, ON_WORDS = 64 };

static const char *const on_lists[] = {"waiting", "alerts"};

static void on_open(ctest_t *test) {
    CHECK(test, club_life_shadow_first_day() && club_life_shadow_two_weeks());
    CHECK(test, club_life_shadow_switch_on());
    CHECK_EQ_U64(test, club_life_google.posts, 0);
}

static void club_life_switched_on_the_reason_is_the_channel(ctest_t *test) {
    uint32_t rows = 2;
    on_open(test);
    CHECK(test, club_life_day_show(ON_FIRST_UPCOMING));
    CHECK(test, strstr(club_life_reply(), "server was not running") == NULL);
    CHECK(test, strstr(club_life_reply(), " off") != NULL);
    for (uint32_t list = 0; list < sizeof on_lists / sizeof on_lists[0]; list++) {
        CHECK(test, club_life_list_count(on_lists[list], "server was not running", &rows));
        CHECK_EQ_U64(test, rows, 0);
    }
}

static void club_life_switched_on_old_posts_are_one_alert(ctest_t *test) {
    uint32_t rows = 2;
    on_open(test);
    CHECK(test, club_life_list_count("alerts", "kind=post_missed", &rows));
    CHECK(test, rows <= 1u);
}

static void club_life_switched_on_without_a_restart_old_posts_are_one_alert(ctest_t *test) {
    uint32_t rows = 2;
    CHECK(test, club_life_shadow_first_day() && club_life_shadow_two_weeks());
    CHECK(test, club_life_call("posting", "\"action\":\"switch_set\",\"channel\":3,\"enabled\":true,\"old_publisher_stopped\":true"));
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK(test, club_life_list_count("alerts", "kind=post_missed", &rows));
    CHECK(test, rows <= 1u);
}

static void club_life_switched_on_events_that_are_over_leave_the_lists(ctest_t *test) {
    uint32_t rows = 2;
    char title[ON_WORDS];
    on_open(test);
    for (uint32_t list = 0; list < sizeof on_lists / sizeof on_lists[0]; list++) {
        for (uint32_t number = 1; number < ON_FIRST_UPCOMING; number++) {
            (void)snprintf(title, sizeof title, "title=Night %02u", (unsigned)number);
            CHECK(test, club_life_list_count(on_lists[list], title, &rows));
            CHECK_EQ_U64(test, rows, 0);
        }
    }
    CHECK(test, club_life_told("\"action\":\"waiting_all\"", "drafts count=16 "));
}

static void club_life_switched_on_the_status_has_no_failure(ctest_t *test) {
    on_open(test);
    CHECK(test, club_life_told("\"action\":\"status\"", "ch=3 "));
    CHECK(test, strstr(club_life_reply(), "fail_reason=ok") == NULL);
}

static void club_life_switched_on_a_person_sends_the_upcoming_one_now(ctest_t *test) {
    char post[CLUB_LIFE_POST_CHARS];
    char call[2 * ON_WORDS];
    on_open(test);
    CHECK(test, club_life_day_post(ON_FIRST_UPCOMING, post));
    (void)snprintf(call, sizeof call, "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"now\"", post);
    CHECK(test, club_life_call("posting", call) && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void club_life_switched_on_an_event_that_is_over_is_not_sent(ctest_t *test) {
    char post[CLUB_LIFE_POST_CHARS];
    char call[2 * ON_WORDS];
    on_open(test);
    CHECK(test, club_life_day_post(1, post));
    (void)snprintf(call, sizeof call, "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"now\"", post);
    CHECK(test, !club_life_call("posting", call));
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_google.posts, 0);
}

static void club_life_switched_on_the_nearest_event_stands_first(ctest_t *test) {
    const char *first;
    CHECK(test, club_life_start(CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES));
    CHECK(test, club_life_day_one());
    CHECK(test, club_life_day_approve(1));
    CHECK(test, club_life_told("\"action\":\"waiting\"", "title=Night 02"));
    first = strstr(club_life_reply(), "title=Night 01");
    CHECK(test, first != NULL && first < strstr(club_life_reply(), "title=Night 02"));
}

CTEST_SUITE("club_life_switched_on",
            {"the_reason_is_the_channel", club_life_switched_on_the_reason_is_the_channel},
            {"old_posts_are_one_alert", club_life_switched_on_old_posts_are_one_alert},
            {"without_a_restart_old_posts_are_one_alert", club_life_switched_on_without_a_restart_old_posts_are_one_alert},
            {"events_that_are_over_leave_the_lists", club_life_switched_on_events_that_are_over_leave_the_lists},
            {"the_status_has_no_failure", club_life_switched_on_the_status_has_no_failure},
            {"the_nearest_event_stands_first", club_life_switched_on_the_nearest_event_stands_first},
            {"a_person_sends_the_upcoming_one_now", club_life_switched_on_a_person_sends_the_upcoming_one_now},
            {"an_event_that_is_over_is_not_sent", club_life_switched_on_an_event_that_is_over_is_not_sent})
