#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_change.h"
#include "ctest/ctest.h"

enum { OUTSTANDING_STEPS = 6, OUTSTANDING_LEAD_S = 180 };

typedef bool (*outstanding_change)(uint32_t number);

static const char outstanding_where[] = "\"action\":\"where\",\"event_id\":\"e1000000000000000000000000000002\"";
static char outstanding_row[CLUB_LIFE_ADVICE_BYTES];

static bool outstanding_send(uint8_t channel) {
    if (!club_life_twins_open(channel) || !club_life_twins_last_week()) return false;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    return club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S);
}

static bool outstanding_says(const char *arguments, const char *words) {
    return club_life_told(arguments, words) && strstr(club_life_reply(), "othing to do") == NULL;
}

static uint32_t outstanding_rows(const char *words) {
    uint32_t count = 0;
    for (uint32_t index = 0; club_life_advice_row(index, outstanding_row); index++) count += strstr(outstanding_row, words) != NULL ? 1u : 0u;
    return count;
}

static void outstanding_one_step(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_advice_open(), 2);
    CHECK_EQ_U64(test, outstanding_rows(" action=resolve pub_id="), 1);
    CHECK_EQ_U64(test, outstanding_rows("do=first settle whether the post is online: see the alert with pub_id="), 1);
    CHECK(test, outstanding_says("\"action\":\"alerts\"", "kind=approval_lost "));
    CHECK(test, outstanding_says(outstanding_where, "post_state="));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "action=resolve") && strstr(club_life_reply(), "othing to do") == NULL);
}

static void outstanding_changed(ctest_t *test, outstanding_change change, int32_t after_start_s) {
    CHECK(test, outstanding_send(CLUB_LIFE_TWINS_TELEGRAM) && club_life_begun_go_to(after_start_s));
    CHECK(test, change(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    outstanding_one_step(test);
    club_life_advice_wants(true);
    CHECK(test, club_life_advice_follow_all(OUTSTANDING_STEPS, false) && club_life_begun_settled(1));
}

static void outstanding_deleted(ctest_t *test, int32_t after_start_s) {
    char message[CLUB_LIFE_POST_CHARS];
    CHECK(test, outstanding_send(CLUB_LIFE_TWINS_TELEGRAM) && club_life_begun_go_to(after_start_s));
    CHECK(test, club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    outstanding_one_step(test);
    (void)snprintf(message, sizeof message, "%u", (unsigned)club_life_twins_message(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_twins_remove(message) && club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "not_online", ""));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_advice_row(0, outstanding_row));
}

static void club_life_outstanding_a_new_title_before_the_start(ctest_t *test) {
    outstanding_changed(test, club_life_twins_rename, CLUB_LIFE_BEGUN_BEFORE_S);
    CHECK(test, !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static void club_life_outstanding_a_new_title_after_the_start(ctest_t *test) {
    outstanding_changed(test, club_life_twins_rename, CLUB_LIFE_BEGUN_AFTER_S);
    CHECK(test, !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static void club_life_outstanding_a_new_start_after_the_start(ctest_t *test) {
    outstanding_changed(test, club_life_twins_move, CLUB_LIFE_BEGUN_AFTER_S);
}

static void club_life_outstanding_not_online_before_the_start(ctest_t *test) {
    outstanding_deleted(test, CLUB_LIFE_BEGUN_BEFORE_S);
    CHECK(test, strstr(outstanding_row, "kind=approval_lost ") != NULL && strstr(outstanding_row, " action=approve ") != NULL);
    club_life_advice_wants(true);
    CHECK(test, club_life_advice_follow_all(OUTSTANDING_STEPS, false) && club_life_begun_settled(1));
}

static void club_life_outstanding_not_online_after_the_start(ctest_t *test) {
    outstanding_deleted(test, CLUB_LIFE_BEGUN_AFTER_S);
    CHECK(test, strstr(outstanding_row, " action=none do=the event has begun, nothing to do") != NULL);
    CHECK_EQ_U64(test, club_life_advice_open(), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
}

static bool outstanding_shows_that_simple_looks(void) {
    return club_life_twins_show(CLUB_LIFE_THIS_WEEK, "nothing yet: Simple is still looking") && strstr(club_life_reply(), "call resolve") == NULL;
}

static void club_life_outstanding_while_simple_still_looks(ctest_t *test) {
    CHECK(test, club_life_begun_unsent(CLUB_LIFE_TWINS_GOOGLE) && club_life_begun_go_to(-OUTSTANDING_LEAD_S));
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_begun_go_to(1));
    CHECK(test, club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(1));
    CHECK_EQ_U64(test, club_life_advice_open(), 1);
    CHECK_EQ_U64(test, outstanding_rows("do=nothing yet: Simple is still looking whether the post is online"), 1);
    CHECK(test, outstanding_says("\"action\":\"alerts\"", "kind=approval_lost "));
    CHECK(test, outstanding_says(outstanding_where, "nothing yet: Simple is still looking whether the post is online"));
    CHECK(test, outstanding_shows_that_simple_looks());
}

CTEST_SUITE("club_life_outstanding",
            {"a_new_title_before_the_start", club_life_outstanding_a_new_title_before_the_start},
            {"a_new_title_after_the_start", club_life_outstanding_a_new_title_after_the_start},
            {"a_new_start_after_the_start", club_life_outstanding_a_new_start_after_the_start},
            {"not_online_before_the_start", club_life_outstanding_not_online_before_the_start},
            {"not_online_after_the_start", club_life_outstanding_not_online_after_the_start},
            {"while_simple_still_looks", club_life_outstanding_while_simple_still_looks})
