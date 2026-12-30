#include <stdio.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_hands.h"
#include "apps/club/app/tests/club_life_spoken.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { KEYS_ARGUMENTS = 256, KEYS_TURNS = 4 };

typedef struct keys_place {
    const char *destinations;
    uint32_t route;
} keys_place;

static const keys_place keys_places[] = {
    [CLUB_LIFE_TWINS_GOOGLE] = {"{\"kind\":3,\"value\":\"100001\"},{\"kind\":4,\"value\":\"200009\"},"
                                "{\"kind\":8,\"value\":\"https://club.example/events/\"}", 3},
    [CLUB_LIFE_TWINS_FACEBOOK] = {"{\"kind\":2,\"value\":\"300009\"}", 4},
    [CLUB_LIFE_TWINS_TELEGRAM] = {"{\"kind\":1,\"value\":\"-1009998887777\"}", 11},
};
static char keys_post[CLUB_LIFE_POST_CHARS];

static bool keys_live(uint8_t channel) {
    return club_life_begun_live(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, keys_post);
}

static bool keys_correct(void) {
    if (!club_life_twins_rename(CLUB_LIFE_THIS_WEEK) || !club_life_pass(CLUB_LIFE_TWINS_SOON_S)) return false;
    return club_life_approve(keys_post) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S);
}

static bool keys_withdraw(void) {
    return club_life_withdraw(keys_post) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S);
}

static bool keys_new_key(void) {
    if (!club_life_told("\"action\":\"alerts\"", "then switch the channel on again")) return false;
    club_life_hands.refuse_key = false;
    return club_life_twins_restart() && club_life_twins_switch(true);
}

static void keys_change_waits(ctest_t *test, uint8_t channel) {
    CHECK(test, keys_live(channel));
    club_life_hands.refuse_key = true;
    CHECK(test, keys_correct() && club_life_hands.refused_keys > 0u);
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
    CHECK(test, keys_new_key() && club_life_begun_settled(1));
    CHECK(test, club_life_begun_edits() == 1u && !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static void keys_deletion_waits(ctest_t *test, uint8_t channel) {
    CHECK(test, keys_live(channel));
    club_life_hands.refuse_key = true;
    CHECK(test, keys_withdraw() && club_life_hands.refused_keys > 0u);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK(test, keys_new_key() && club_life_begun_settled(0));
}

static bool keys_new_place(uint8_t channel) {
    static char arguments[KEYS_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":%u,\"destinations\":[%s]",
                   (unsigned)channel, keys_places[channel].destinations);
    return club_life_call("posting", arguments);
}

static void keys_only_the_notice_stays(ctest_t *test) {
    CHECK(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u && !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_begun_edits() == 0u && club_life_spoken_only_a_notice());
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_OVER_S) && club_life_begun_settled(1));
}

static void keys_place_then_change(ctest_t *test, uint8_t channel) {
    CHECK(test, keys_live(channel) && keys_new_place(channel));
    CHECK(test, keys_correct() && club_life_begun_edits() == 0u);
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK) && club_life_spoken_all(CLUB_LIFE_THIS_WEEK, KEYS_TURNS, false));
    keys_only_the_notice_stays(test);
}

static void keys_place_then_deletion(ctest_t *test, uint8_t channel) {
    CHECK(test, keys_live(channel) && keys_new_place(channel));
    CHECK(test, keys_withdraw() && club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u);
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK) && club_life_spoken_all(CLUB_LIFE_THIS_WEEK, KEYS_TURNS, false));
    CHECK(test, club_life_begun_settled(0));
}

static void keys_route_off(ctest_t *test, uint8_t channel) {
    char arguments[KEYS_ARGUMENTS];
    CHECK(test, club_life_begun_unsent(channel) && club_life_twins_plan(CLUB_LIFE_THIS_WEEK));
    (void)snprintf(arguments, sizeof arguments,
                   "\"action\":\"route_set\",\"route_id\":%u,\"channel\":%u,\"brand\":1,\"kind_mask\":1,\"enabled\":false,\"lang\":\"en\"",
                   (unsigned)keys_places[channel].route, (unsigned)channel);
    CHECK(test, club_life_call("posting", arguments) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "no rule sends this event to this channel any more"));
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK) && club_life_spoken_all(CLUB_LIFE_THIS_WEEK, KEYS_TURNS, false));
    CHECK(test, club_life_begun_settled(0));
}

static void club_life_keys_telegram_change_waits_for_a_new_key(ctest_t *test) {
    keys_change_waits(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_keys_google_change_waits_for_a_new_key(ctest_t *test) {
    keys_change_waits(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_keys_facebook_change_waits_for_a_new_key(ctest_t *test) {
    keys_change_waits(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_keys_telegram_deletion_waits_for_a_new_key(ctest_t *test) {
    keys_deletion_waits(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_keys_google_deletion_waits_for_a_new_key(ctest_t *test) {
    keys_deletion_waits(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_keys_facebook_deletion_waits_for_a_new_key(ctest_t *test) {
    keys_deletion_waits(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_keys_telegram_new_place_and_a_change(ctest_t *test) {
    keys_place_then_change(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_keys_google_new_place_and_a_change(ctest_t *test) {
    keys_place_then_change(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_keys_facebook_new_place_and_a_change(ctest_t *test) {
    keys_place_then_change(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_keys_telegram_new_place_and_a_deletion(ctest_t *test) {
    keys_place_then_deletion(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_keys_google_new_place_and_a_deletion(ctest_t *test) {
    keys_place_then_deletion(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_keys_facebook_new_place_and_a_deletion(ctest_t *test) {
    keys_place_then_deletion(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_keys_telegram_route_off_while_planned(ctest_t *test) {
    keys_route_off(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_keys_google_route_off_while_planned(ctest_t *test) {
    keys_route_off(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_keys_facebook_route_off_while_planned(ctest_t *test) {
    keys_route_off(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_keys",
            {"telegram_change_waits_for_a_new_key", club_life_keys_telegram_change_waits_for_a_new_key},
            {"google_change_waits_for_a_new_key", club_life_keys_google_change_waits_for_a_new_key},
            {"facebook_change_waits_for_a_new_key", club_life_keys_facebook_change_waits_for_a_new_key},
            {"telegram_deletion_waits_for_a_new_key", club_life_keys_telegram_deletion_waits_for_a_new_key},
            {"google_deletion_waits_for_a_new_key", club_life_keys_google_deletion_waits_for_a_new_key},
            {"facebook_deletion_waits_for_a_new_key", club_life_keys_facebook_deletion_waits_for_a_new_key},
            {"telegram_new_place_and_a_change", club_life_keys_telegram_new_place_and_a_change},
            {"google_new_place_and_a_change", club_life_keys_google_new_place_and_a_change},
            {"facebook_new_place_and_a_change", club_life_keys_facebook_new_place_and_a_change},
            {"telegram_new_place_and_a_deletion", club_life_keys_telegram_new_place_and_a_deletion},
            {"google_new_place_and_a_deletion", club_life_keys_google_new_place_and_a_deletion},
            {"facebook_new_place_and_a_deletion", club_life_keys_facebook_new_place_and_a_deletion},
            {"telegram_route_off_while_planned", club_life_keys_telegram_route_off_while_planned},
            {"google_route_off_while_planned", club_life_keys_google_route_off_while_planned},
            {"facebook_route_off_while_planned", club_life_keys_facebook_route_off_while_planned})
