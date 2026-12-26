#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_spoken.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static char removed_post[CLUB_LIFE_POST_CHARS];

static bool removed_live(uint8_t channel) {
    if (!club_life_twins_open(channel) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, removed_post)) return false;
    return club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S);
}

static bool removed_renamed(void) {
    return club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static bool removed_approved(void) {
    return removed_renamed() && club_life_approve(removed_post) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S);
}

static bool removed_new_place(void) {
    return club_life_call("posting", "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":10,"
                                     "\"destinations\":[{\"kind\":1,\"value\":\"-1009998887777\"}]");
}

static bool removed_scheduled(void) {
    static char arguments[CLUB_LIFE_POST_CHARS + 64];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"now\"", removed_post);
    return club_life_call("posting", arguments);
}

static bool removed_only_the_new_one_is_live(void) {
    const char *online;
    if (!club_life_show(removed_post) || strstr(club_life_reply(), "\\u000astate: live") == NULL) return false;
    online = strstr(club_life_reply(), " state=live");
    return online != NULL && strstr(online + 1, " state=live") == NULL && strstr(club_life_reply(), " state=withdrawn") != NULL;
}

static void removed_ends(ctest_t *test) {
    CHECK(test, club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S) && !club_life_told("\"action\":\"alerts\"", "two posts are online"));
    CHECK(test, !club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK(test, removed_only_the_new_one_is_live());
}

static void removed_as_told(ctest_t *test) {
    CHECK(test, club_life_spoken_alert_if_wrong(CLUB_LIFE_THIS_WEEK));
    removed_ends(test);
}

static bool removed_said(void) {
    club_life_twins_by_hand(CLUB_LIFE_THIS_WEEK);
    return club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "not_online", "");
}

static void club_life_removed_as_told_after_a_new_place(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_TELEGRAM) && removed_new_place() && removed_approved());
    CHECK(test, club_life_told("\"action\":\"alerts\"", " action=reject ") && strstr(club_life_reply(), "remove it by hand") == NULL);
    CHECK(test, club_life_spoken_do(CLUB_LIFE_THIS_WEEK, "call withdraw"));
    club_life_twins_by_hand(CLUB_LIFE_THIS_WEEK);
    CHECK(test, club_life_advice_answer("not_online") && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK(test, club_life_spoken_do(CLUB_LIFE_THIS_WEEK, "edit, approve and schedule"));
    removed_ends(test);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
}

static void club_life_removed_as_told_viber(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_VIBER) && removed_approved());
    removed_as_told(test);
}

static void club_life_removed_as_told_instagram(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_INSTAGRAM) && removed_approved());
    removed_as_told(test);
}

static void club_life_removed_said_first_viber(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_VIBER) && removed_approved());
    CHECK(test, removed_said() && strstr(club_life_reply(), "call schedule to send it") != NULL);
    CHECK(test, removed_scheduled());
    removed_ends(test);
}

static void club_life_removed_said_first_instagram(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_INSTAGRAM) && removed_approved());
    CHECK(test, removed_said() && removed_scheduled());
    removed_ends(test);
}

static void club_life_removed_said_before_the_approval(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_VIBER) && removed_renamed());
    CHECK(test, removed_said() && club_life_approve(removed_post) && removed_scheduled());
    removed_ends(test);
}

static void club_life_removed_said_after_a_new_place(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_TELEGRAM) && removed_new_place() && removed_renamed());
    CHECK(test, removed_said() && club_life_approve(removed_post) && removed_scheduled());
    removed_ends(test);
}

static void club_life_removed_said_after_an_approval_for_the_old_message(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_TELEGRAM) && removed_new_place() && removed_approved());
    CHECK(test, !removed_said() && strstr(club_life_reply(), "call withdraw, then do what its answer says") != NULL);
    CHECK(test, club_life_spoken_do(CLUB_LIFE_THIS_WEEK, "call withdraw, then do what its answer says, then edit, approve and schedule"));
    removed_ends(test);
}

static void club_life_removed_said_after_the_start(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_VIBER) && removed_approved() && club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, removed_said() && strstr(club_life_reply(), "schedule") == NULL);
    CHECK(test, club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S) && !club_life_told("\"action\":\"alerts\"", "still online"));
}

static void club_life_removed_another_answer_asks_for_no_deletion(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_VIBER) && removed_approved());
    CHECK(test, !club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", ""));
    CHECK(test, strstr(club_life_reply(), "it is known that this post is online") != NULL && strstr(club_life_reply(), "delete it") == NULL);
}

static void club_life_removed_said_without_a_new_text(ctest_t *test) {
    CHECK(test, removed_live(CLUB_LIFE_TWINS_VIBER) && !removed_said());
    CHECK(test, strstr(club_life_reply(), "Nothing is left to do") == NULL && strstr(club_life_reply(), "withdraw") != NULL);
}

CTEST_SUITE("club_life_removed", {"as_told_after_a_new_place", club_life_removed_as_told_after_a_new_place},
            {"as_told_viber", club_life_removed_as_told_viber}, {"as_told_instagram", club_life_removed_as_told_instagram},
            {"said_first_viber", club_life_removed_said_first_viber}, {"said_first_instagram", club_life_removed_said_first_instagram},
            {"said_before_the_approval", club_life_removed_said_before_the_approval},
            {"said_after_a_new_place", club_life_removed_said_after_a_new_place},
            {"said_after_an_approval_for_the_old_message", club_life_removed_said_after_an_approval_for_the_old_message},
            {"said_after_the_start", club_life_removed_said_after_the_start},
            {"another_answer_asks_for_no_deletion", club_life_removed_another_answer_asks_for_no_deletion},
            {"said_without_a_new_text", club_life_removed_said_without_a_new_text})
