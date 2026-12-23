#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_begun.h"
#include "ctest/ctest.h"

enum { BEGUN_PLANNED_ARGUMENTS = 128 };

static const char begun_planned_key[] = "0123456789abcdef0123456789abcdef";

static void begun_planned_first(ctest_t *test, uint8_t channel) {
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_begun_unsent(channel) && club_life_begun_go_to(CLUB_LIFE_BEGUN_BEFORE_S));
    CHECK(test, club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_approve(post));
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, !club_life_schedule(post, CLUB_LIFE_TWINS_SOON_S) && club_life_begun_reply_is_clean());
    CHECK(test, strstr(club_life_reply(), "already started on ") != NULL);
    CHECK(test, club_life_begun_settled(0));
}

static void begun_planned_written(ctest_t *test, uint8_t channel) {
    char arguments[BEGUN_PLANNED_ARGUMENTS];
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_begun_unsent(channel) && club_life_begun_go_to(-CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, club_life_compose(begun_planned_key, CLUB_LIFE_HOUR_S, post) && club_life_approve(post));
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"now\"", post);
    CHECK(test, club_life_call("posting", arguments) && club_life_begun_settled(0));
    CHECK_EQ_U64(test, club_life_twins_text(begun_planned_key), 1);
}

static void club_life_begun_planned_telegram_a_first_post_with_due_utc_is_refused_after_the_start(ctest_t *test) {
    begun_planned_first(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_begun_planned_telegram_a_written_post_goes_with_at_now(ctest_t *test) {
    begun_planned_written(test, CLUB_LIFE_TWINS_TELEGRAM);
}

CTEST_SUITE("club_life_begun_planned",
            {"telegram_a_first_post_with_due_utc_is_refused_after_the_start",
             club_life_begun_planned_telegram_a_first_post_with_due_utc_is_refused_after_the_start},
            {"telegram_a_written_post_goes_with_at_now", club_life_begun_planned_telegram_a_written_post_goes_with_at_now})
