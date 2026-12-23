#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { TYPED_SETTLE_S = 300, TYPED_LONG_S = 2700, TYPED_STEPS = 5 };

typedef struct typed_case {
    uint8_t channel;
    const char *number;
    bool withdrawn_first;
    uint32_t looks_s;
} typed_case;

static const char typed_by_hand[] = "By hand";

static void typed_rename(char *text) {
    char *place = strstr(text, "Band 02");
    if (place != NULL) memcpy(place, typed_by_hand, sizeof typed_by_hand - 1u);
}

static void typed_write_by_hand(uint8_t channel) {
    if (channel == CLUB_LIFE_TWINS_TELEGRAM) {
        club_life_telegram.asked[club_life_telegram.sends] = club_life_telegram.asked[club_life_telegram.sends - 1u];
        typed_rename(club_life_telegram.asked[club_life_telegram.sends++].body);
    } else if (channel == CLUB_LIFE_TWINS_GOOGLE) {
        club_life_google.made[club_life_google.posts] = club_life_google.made[club_life_google.posts - 1u];
        typed_rename(club_life_google.made[club_life_google.posts++].body);
    } else {
        club_life_facebook.made[club_life_facebook.posts] = club_life_facebook.made[club_life_facebook.posts - 1u];
        typed_rename(club_life_facebook.made[club_life_facebook.posts++].text);
    }
}

static bool typed_bring(uint8_t channel) {
    if (!club_life_twins_open(channel) || !club_life_twins_last_week()) return false;
    club_life_telegram.side = CLUB_LIFE_SIDE_LOST;
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.lose_posts = 1;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    if (!club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(TYPED_LONG_S)) return false;
    club_life_twins_well();
    typed_write_by_hand(channel);
    return club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u && club_life_twins_text(typed_by_hand) == 1u;
}

static bool typed_withdraw(void) {
    char post[CLUB_LIFE_POST_CHARS];
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_withdraw(post);
}

static bool typed_look_comes(const typed_case *story) {
    uint32_t before = club_life_twins_looks();
    if (!club_life_twins_quiet(story->looks_s) || !club_life_pass(TYPED_LONG_S)) return false;
    return story->channel == CLUB_LIFE_TWINS_TELEGRAM || club_life_twins_looks() > before;
}

static bool typed_act(const typed_case *story) {
    if (story->withdrawn_first && !typed_withdraw()) return false;
    if (!club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", story->number)) return false;
    if (story->looks_s > 0u && !typed_look_comes(story)) return false;
    return (story->withdrawn_first || typed_withdraw()) && club_life_pass(TYPED_SETTLE_S);
}

static void typed_stays(ctest_t *test, const typed_case *story) {
    CHECK(test, typed_bring(story->channel));
    CHECK(test, typed_act(story));
    CHECK_EQ_U64(test, club_life_twins_text(typed_by_hand), 1);
    CHECK_EQ_U64(test, club_life_telegram.deletes + club_life_google.deletes + club_life_facebook.deletes, 0);
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_advice_follow_all(TYPED_STEPS, false));
    CHECK(test, club_life_twins_restart() && club_life_pass(TYPED_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK_EQ_U64(test, club_life_twins_text(typed_by_hand), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
}

static void club_life_typed_telegram_a_message_of_a_person_is_not_deleted(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_TELEGRAM, ",\"message\":\"44\"", false, 0};
    typed_stays(test, &story);
}

static void club_life_typed_telegram_a_number_after_the_withdrawal_deletes_nothing(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_TELEGRAM, ",\"message\":\"44\"", true, 0};
    typed_stays(test, &story);
}

static void club_life_typed_google_a_message_of_a_person_is_not_deleted(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live3\"", false, 0};
    typed_stays(test, &story);
}

static void club_life_typed_google_a_number_after_the_withdrawal_deletes_nothing(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live3\"", true, 0};
    typed_stays(test, &story);
}

static void club_life_typed_facebook_a_message_of_a_person_is_not_deleted(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9003\"", false, 0};
    typed_stays(test, &story);
}

static void club_life_typed_facebook_a_number_after_the_withdrawal_deletes_nothing(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9003\"", true, 0};
    typed_stays(test, &story);
}

static void club_life_typed_telegram_a_day_does_not_make_the_number_ours(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_TELEGRAM, ",\"message\":\"44\"", false, CLUB_LIFE_DAY_S};
    typed_stays(test, &story);
}

static void club_life_typed_google_a_look_does_not_make_the_number_ours(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live3\"", false, CLUB_LIFE_DAY_S};
    typed_stays(test, &story);
}

static void club_life_typed_facebook_a_look_does_not_make_the_number_ours(ctest_t *test) {
    static const typed_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9003\"", false, CLUB_LIFE_DAY_S};
    typed_stays(test, &story);
}

CTEST_SUITE("club_life_typed",
            {"telegram_a_message_of_a_person_is_not_deleted", club_life_typed_telegram_a_message_of_a_person_is_not_deleted},
            {"telegram_a_number_after_the_withdrawal_deletes_nothing", club_life_typed_telegram_a_number_after_the_withdrawal_deletes_nothing},
            {"google_a_message_of_a_person_is_not_deleted", club_life_typed_google_a_message_of_a_person_is_not_deleted},
            {"google_a_number_after_the_withdrawal_deletes_nothing", club_life_typed_google_a_number_after_the_withdrawal_deletes_nothing},
            {"facebook_a_message_of_a_person_is_not_deleted", club_life_typed_facebook_a_message_of_a_person_is_not_deleted},
            {"facebook_a_number_after_the_withdrawal_deletes_nothing", club_life_typed_facebook_a_number_after_the_withdrawal_deletes_nothing},
            {"telegram_a_day_does_not_make_the_number_ours", club_life_typed_telegram_a_day_does_not_make_the_number_ours},
            {"google_a_look_does_not_make_the_number_ours", club_life_typed_google_a_look_does_not_make_the_number_ours},
            {"facebook_a_look_does_not_make_the_number_ours", club_life_typed_facebook_a_look_does_not_make_the_number_ours})
