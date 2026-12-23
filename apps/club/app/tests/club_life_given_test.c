#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { GIVEN_SETTLE_S = 300, GIVEN_LONG_S = 2700, GIVEN_STEPS = 5, GIVEN_LOOK_AGAIN_S = 3 * 3600 };

typedef struct given_case {
    uint8_t channel;
    const char *number;
} given_case;

static char given_before[CLUB_LIFE_GOOGLE_BODY];
static char given_row[CLUB_LIFE_ADVICE_BYTES];

static bool given_bring(const given_case *story) {
    if (!club_life_twins_open(story->channel) || !club_life_twins_last_week()) return false;
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.lose_posts = 1;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    if (!club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(GIVEN_LONG_S)) return false;
    club_life_twins_well();
    if (!club_life_twins_move(CLUB_LIFE_THIS_WEEK) || !club_life_pass(GIVEN_SETTLE_S)) return false;
    return club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u;
}

static void given_ends_well(ctest_t *test) {
    CHECK(test, club_life_advice_follow_all(GIVEN_STEPS, false));
    CHECK(test, club_life_twins_restart() && club_life_pass(GIVEN_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
}

static const char *given_message(uint8_t channel) {
    return channel == CLUB_LIFE_TWINS_GOOGLE ? club_life_google.made[club_life_google.posts - 1u].body
                                             : club_life_facebook.made[club_life_facebook.posts - 1u].text;
}

static void given_nothing_was_touched(ctest_t *test, const given_case *story) {
    CHECK_EQ_U64(test, club_life_google.posts + club_life_facebook.posts, 2);
    CHECK_EQ_U64(test, club_life_google.edits + club_life_facebook.edits, 0);
    CHECK_EQ_U64(test, club_life_google.deletes + club_life_facebook.deletes, 0);
    CHECK_EQ_STR(test, given_message(story->channel), given_before);
}

static void given_approval_says_so(ctest_t *test) {
    CHECK(test, club_life_advice_row(0, given_row) && strstr(given_row, " action=approve ") != NULL);
    CHECK(test, club_life_advice_follow(given_row) && strstr(club_life_reply(), "Simple has changed nothing") != NULL);
    CHECK(test, club_life_pass(GIVEN_SETTLE_S));
}

static void given_alert_says_so(ctest_t *test) {
    CHECK(test, club_life_advice_row(0, given_row) && strstr(given_row, "reason=Simple has changed nothing: the number") != NULL);
    CHECK(test, strstr(given_row, "do=look first whether message ") != NULL && strstr(given_row, "leave that message alone") != NULL);
    CHECK(test, strstr(given_row, " on the channel. Then correct the text there by hand (also the date and time, if the channel shows them), then call"
                                   " resolve with outcome \\\"online\\\"") != NULL);
}

static void given_moves_the_hour(void) {
    static const char field[] = "\"startTime\":{\"hours\":";
    static char after[CLUB_LIFE_GOOGLE_BODY];
    char *place = strstr(given_before, field);
    char *end = NULL;
    unsigned long hour;
    size_t head;
    if (place == NULL) return;
    place += strlen(field);
    hour = strtoul(place, &end, 10);
    (void)snprintf(after, sizeof after, "%s", end);
    head = (size_t)(place - given_before);
    (void)snprintf(place, sizeof given_before - head, "%lu%s", hour + 1u, after);
}

static void given_right(ctest_t *test, const given_case *story) {
    CHECK(test, given_bring(story));
    (void)snprintf(given_before, sizeof given_before, "%s", given_message(story->channel));
    CHECK(test, given_before[0] != '\0');
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", story->number));
    given_approval_says_so(test);
    given_alert_says_so(test);
    given_nothing_was_touched(test, story);
    given_ends_well(test);
    given_moves_the_hour();
    given_nothing_was_touched(test, story);
}

static void given_put_right(ctest_t *test, const given_case *wrong, const given_case *right, const char *taken) {
    static const char owner[] = "belongs to another post on this channel, the post for \\\"";
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, given_bring(wrong));
    (void)snprintf(given_before, sizeof given_before, "%s", given_message(wrong->channel));
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", wrong->number));
    given_approval_says_so(test);
    CHECK(test, !club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", taken) && strstr(club_life_reply(), owner) != NULL);
    CHECK(test, club_life_twins_id(CLUB_LIFE_LAST_WEEK, post) && !club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", taken));
    CHECK(test, strstr(club_life_reply(), post) != NULL);
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", right->number));
    given_ends_well(test);
    given_nothing_was_touched(test, right);
}

static void given_leaves_by_withdrawing(ctest_t *test) {
    static const char way_out[] = "state: withdrawn, as far as Simple knows the message is still on the channel";
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_twins_id(CLUB_LIFE_THIS_WEEK, post));
    CHECK(test, club_life_withdraw(post) && strstr(club_life_reply(), "Simple has deleted nothing") != NULL);
    CHECK(test, club_life_pass(GIVEN_SETTLE_S) && club_life_show(post) && strstr(club_life_reply(), way_out) != NULL);
    CHECK_EQ_U64(test, club_life_advice_open(), 1);
    club_life_twins_by_hand(CLUB_LIFE_THIS_WEEK);
    CHECK(test, club_life_withdraw(post) && club_life_show(post) && strstr(club_life_reply(), way_out) == NULL);
}

static void given_mistyped(ctest_t *test, const given_case *story) {
    CHECK(test, given_bring(story));
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", story->number));
    (void)club_life_advice_follow_all(GIVEN_STEPS, true);
    CHECK(test, club_life_pass(GIVEN_LOOK_AGAIN_S) && club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    given_leaves_by_withdrawing(test);
    CHECK_EQ_U64(test, club_life_google.edits + club_life_facebook.edits + club_life_google.deletes + club_life_facebook.deletes, 0);
    CHECK(test, club_life_twins_restart() && club_life_pass(GIVEN_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
}

static void given_of_another_post(ctest_t *test, const given_case *story) {
    CHECK(test, given_bring(story));
    CHECK(test, !club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", story->number));
    given_ends_well(test);
}

static void club_life_given_google_the_right_number_is_corrected_by_hand(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live2\""};
    given_right(test, &story);
}

static void club_life_given_google_a_mistyped_number_has_a_way_out(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live9\""};
    given_mistyped(test, &story);
}

static void club_life_given_google_a_mistyped_number_is_put_right(ctest_t *test) {
    static const given_case wrong = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live9\""};
    static const given_case right = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live2\""};
    given_put_right(test, &wrong, &right, ",\"message\":\"live1\"");
}

static void club_life_given_facebook_a_mistyped_number_is_put_right(ctest_t *test) {
    static const given_case wrong = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9099\""};
    static const given_case right = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9002\""};
    given_put_right(test, &wrong, &right, ",\"message\":\"300003_9001\"");
}

static void club_life_given_google_the_number_of_another_post_is_refused(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live1\""};
    given_of_another_post(test, &story);
}

static void club_life_given_facebook_the_right_number_is_corrected_by_hand(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9002\""};
    given_right(test, &story);
}

static void club_life_given_facebook_a_mistyped_number_has_a_way_out(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9099\""};
    given_mistyped(test, &story);
}

static void club_life_given_facebook_the_number_of_another_post_is_refused(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9001\""};
    given_of_another_post(test, &story);
}

CTEST_SUITE("club_life_given",
            {"google_the_right_number_is_corrected_by_hand", club_life_given_google_the_right_number_is_corrected_by_hand},
            {"google_a_mistyped_number_has_a_way_out", club_life_given_google_a_mistyped_number_has_a_way_out},
            {"google_a_mistyped_number_is_put_right", club_life_given_google_a_mistyped_number_is_put_right},
            {"facebook_a_mistyped_number_is_put_right", club_life_given_facebook_a_mistyped_number_is_put_right},
            {"google_the_number_of_another_post_is_refused", club_life_given_google_the_number_of_another_post_is_refused},
            {"facebook_the_right_number_is_corrected_by_hand", club_life_given_facebook_the_right_number_is_corrected_by_hand},
            {"facebook_a_mistyped_number_has_a_way_out", club_life_given_facebook_a_mistyped_number_has_a_way_out},
            {"facebook_the_number_of_another_post_is_refused", club_life_given_facebook_the_number_of_another_post_is_refused})
