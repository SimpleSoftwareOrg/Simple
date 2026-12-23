#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/parse.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum { REPORTED_LONG_S = 2700, REPORTED_STEPS = 5, REPORTED_NAME = 64, REPORTED_HEX = 16, REPORTED_ID_CHARS = 32 };

typedef struct reported_case {
    uint8_t channel;
    const char *name;
} reported_case;

typedef struct reported_fact {
    editorial_pub_live_report fact;
    char name[REPORTED_NAME];
} reported_fact;

static const reported_case reported_google = {CLUB_LIFE_TWINS_GOOGLE, "accounts/100001/locations/200002/localPosts/live1"};
static const reported_case reported_facebook = {CLUB_LIFE_TWINS_FACEBOOK, "300003_9001"};
static const char reported_old_words[] = "Loud";
static const char reported_new_words[] = "New words Band 02";
static char reported_pub[REPORTED_ID_CHARS + 1];

static bool reported_keep_pub(void) {
    static const char before[] = "\\u000apub ";
    const char *place;
    if (!club_life_twins_show(CLUB_LIFE_THIS_WEEK, before)) return false;
    place = strstr(club_life_reply(), before) + strlen(before);
    memcpy(reported_pub, place, REPORTED_ID_CHARS);
    return strspn(reported_pub, "0123456789abcdef") == REPORTED_ID_CHARS;
}

static bool reported_not_online(uint8_t channel) {
    if (!club_life_twins_open(channel)) return false;
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.lose_posts = 1;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    if (!club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(REPORTED_LONG_S) || !reported_keep_pub()) return false;
    club_life_twins_well();
    if (!club_life_advice_settle_pub(reported_pub, "online") || !club_life_pass(CLUB_LIFE_TWINS_MINUTE_S)) return false;
    if (!club_life_twins_move(CLUB_LIFE_THIS_WEEK) || !club_life_pass(CLUB_LIFE_TWINS_MINUTE_S)) return false;
    return club_life_advice_settle_pub(reported_pub, "not_online") && club_life_pass(CLUB_LIFE_TWINS_MINUTE_S);
}

static bool reported_push(const reported_case *story) {
    reported_fact report = {.fact = {.live_utc = club_life_wall(), .confirmed = 1u, .actor = EDITORIAL_PUB_ACTOR_SYSTEM,
                                     .sender = EDITORIAL_PUB_ACTOR_SYSTEM}};
    uint32_t bytes = (uint32_t)(offsetof(reported_fact, name) + strlen(story->name));
    report.fact.channel = story->channel;
    report.fact.remote_id_bytes = (uint16_t)strlen(story->name);
    memcpy(report.name, story->name, strlen(story->name));
    for (size_t place = 0; place < EDITORIAL_ID_BYTES; place++) {
        int high = core_parse_hex_nibble(reported_pub[place * 2u]);
        int low = core_parse_hex_nibble(reported_pub[place * 2u + 1u]);
        unsigned value = (unsigned)high * REPORTED_HEX + (unsigned)low;
        memcpy(&report.fact.pub_id[place], &value, sizeof report.fact.pub_id[place]);
    }
    return club_order_push(CLUB_POSTING, EDITORIAL_PUB_LIVE_REPORT, &report, bytes);
}

static bool reported_new_text_planned(void) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) || !club_life_twins_edit(CLUB_LIFE_THIS_WEEK, reported_new_words)) return false;
    return club_life_schedule(post, 2u * CLUB_LIFE_HOUR_S);
}

static bool reported_is_other_draft(const char *row) {
    char post[CLUB_LIFE_POST_CHARS];
    return club_life_twins_id(CLUB_LIFE_LAST_WEEK, post) && strstr(row, post) != NULL;
}

static bool reported_one_alert(const char *words) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    uint32_t ours = 0;
    uint32_t others = 0;
    for (uint32_t index = 0; club_life_advice_row(index, row); index++) {
        bool waits = strstr(row, "kind=draft_wait ") != NULL && reported_is_other_draft(row);
        if (strstr(row, words) != NULL && strstr(row, reported_pub) != NULL) ours++;
        else if (!waits) others++;
        if (!waits) (void)fprintf(stderr, "alert: %s\n", row);
    }
    return ours == 1u && others == 0u;
}

static void reported_ends_well(ctest_t *test) {
    CHECK(test, club_life_twins_restart() && club_life_pass(REPORTED_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_text(reported_new_words), 1);
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
}

static void reported_waits(ctest_t *test, const reported_case *story) {
    CHECK(test, reported_not_online(story->channel) && reported_new_text_planned());
    CHECK(test, reported_push(story) && club_life_pass(CLUB_LIFE_HOUR_S * 3u));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_text(reported_new_words), 0);
    CHECK(test, reported_one_alert("neither changes nor deletes it, and the new text was not sent"));
    CHECK(test, club_life_advice_follow_all(REPORTED_STEPS, false));
    reported_ends_well(test);
}

static void reported_old_goes(ctest_t *test, const reported_case *story) {
    if (story->channel == CLUB_LIFE_TWINS_GOOGLE) club_life_google_by_hand(reported_old_words);
    else club_life_facebook_by_hand(reported_old_words);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK(test, club_life_advice_settle_pub(reported_pub, "not_online"));
    CHECK(test, club_life_advice_follow_all(REPORTED_STEPS, false));
}

static void reported_is_out(ctest_t *test, const reported_case *story) {
    CHECK(test, reported_not_online(story->channel) && club_life_twins_edit(CLUB_LIFE_THIS_WEEK, reported_new_words));
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_MINUTE_S * 5u));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 2);
    CHECK(test, reported_push(story) && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK(test, reported_one_alert("two posts are online"));
    reported_old_goes(test, story);
    reported_ends_well(test);
}

static void club_life_reported_google_the_new_text_is_not_sent(ctest_t *test) {
    reported_waits(test, &reported_google);
}

static void club_life_reported_google_two_are_online(ctest_t *test) {
    reported_is_out(test, &reported_google);
}

static void club_life_reported_facebook_the_new_text_is_not_sent(ctest_t *test) {
    reported_waits(test, &reported_facebook);
}

static void club_life_reported_facebook_two_are_online(ctest_t *test) {
    reported_is_out(test, &reported_facebook);
}

CTEST_SUITE("club_life_reported",
            {"google_the_new_text_is_not_sent", club_life_reported_google_the_new_text_is_not_sent},
            {"google_two_are_online", club_life_reported_google_two_are_online},
            {"facebook_the_new_text_is_not_sent", club_life_reported_facebook_the_new_text_is_not_sent},
            {"facebook_two_are_online", club_life_reported_facebook_two_are_online})
