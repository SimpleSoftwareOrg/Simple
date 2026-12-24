#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { WRONG_NUMBER_LONG_S = 2700, WRONG_NUMBER_ARGUMENTS = 128, WRONG_NUMBER_WORDS = 160 };

typedef enum wrong_number_reads { WRONG_NUMBER_ANSWER = 0, WRONG_NUMBER_ALERT = 1, WRONG_NUMBER_SHOW = 2 } wrong_number_reads;

static const char wrong_number_others[] = "Band 77";
static const char *const wrong_number_typed[] = {
    [CLUB_LIFE_TWINS_GOOGLE] = "live3", [CLUB_LIFE_TWINS_FACEBOOK] = "300003_9003", [CLUB_LIFE_TWINS_TELEGRAM] = "44"};

static void wrong_number_rename(char *text) {
    char *place = strstr(text, "Band 02");
    if (place != NULL) memcpy(place, wrong_number_others, sizeof wrong_number_others - 1u);
}

static void wrong_number_other_post(uint8_t channel) {
    if (channel == CLUB_LIFE_TWINS_TELEGRAM) {
        club_life_telegram.asked[club_life_telegram.sends] = club_life_telegram.asked[club_life_telegram.sends - 1u];
        wrong_number_rename(club_life_telegram.asked[club_life_telegram.sends].body);
        club_life_telegram.sends++;
    } else if (channel == CLUB_LIFE_TWINS_GOOGLE) {
        club_life_google.made[club_life_google.posts] = club_life_google.made[club_life_google.posts - 1u];
        wrong_number_rename(club_life_google.made[club_life_google.posts].body);
        club_life_google.posts++;
    } else {
        club_life_facebook.made[club_life_facebook.posts] = club_life_facebook.made[club_life_facebook.posts - 1u];
        wrong_number_rename(club_life_facebook.made[club_life_facebook.posts].text);
        club_life_facebook.posts++;
    }
}

static bool wrong_number_open(uint8_t channel) {
    char typed[WRONG_NUMBER_ARGUMENTS];
    if (!club_life_twins_open(channel) || !club_life_twins_last_week()) return false;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    if (!club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(WRONG_NUMBER_LONG_S)) return false;
    club_life_twins_well();
    wrong_number_other_post(channel);
    (void)snprintf(typed, sizeof typed, ",\"message\":\"%s\"", wrong_number_typed[channel]);
    return club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", typed) && club_life_pass(CLUB_LIFE_TWINS_MINUTE_S);
}

static bool wrong_number_withdraw(void) {
    char post[CLUB_LIFE_POST_CHARS];
    char arguments[WRONG_NUMBER_ARGUMENTS];
    if (!club_life_twins_id(CLUB_LIFE_THIS_WEEK, post)) return false;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"withdraw\",\"post_id\":\"%s\"", post);
    return club_life_call("posting", arguments);
}

static const char *wrong_number_words(wrong_number_reads reads) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    char post[CLUB_LIFE_POST_CHARS];
    if (reads == WRONG_NUMBER_ANSWER) return club_life_reply();
    if (!club_life_pass(WRONG_NUMBER_LONG_S)) return "";
    if (reads == WRONG_NUMBER_ALERT) return club_life_advice_row(0, row) ? row : "";
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_show(post) ? club_life_reply() : "";
}

static bool wrong_number_says_look(const char *words, const char *message) {
    char look[WRONG_NUMBER_WORDS];
    (void)snprintf(look, sizeof look, "ook first whether message %s is this post", message);
    return strstr(words, look) != NULL && strstr(words, "leave that message alone and find this post on the channel") != NULL;
}

static bool wrong_number_deletes(const char *words, const char *message) {
    if (!wrong_number_says_look(words, message)) return club_life_twins_remove(message);
    club_life_twins_by_hand(CLUB_LIFE_THIS_WEEK);
    return true;
}

static void wrong_number_run(ctest_t *test, uint8_t channel, wrong_number_reads reads) {
    const char *words;
    CHECK(test, wrong_number_open(channel) && wrong_number_withdraw());
    words = wrong_number_words(reads);
    CHECK(test, strstr(words, "by hand") != NULL);
    CHECK(test, wrong_number_deletes(words, wrong_number_typed[channel]));
    CHECK_EQ_U64(test, club_life_twins_text(wrong_number_others), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK(test, !wrong_number_withdraw() && club_life_advice_answer("not_online") && club_life_pass(WRONG_NUMBER_LONG_S));
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
    CHECK_EQ_U64(test, club_life_twins_text(wrong_number_others), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static void club_life_wrong_number_telegram_answer(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_TELEGRAM, WRONG_NUMBER_ANSWER);
}

static void club_life_wrong_number_telegram_alert(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_TELEGRAM, WRONG_NUMBER_ALERT);
}

static void club_life_wrong_number_telegram_show(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_TELEGRAM, WRONG_NUMBER_SHOW);
}

static void club_life_wrong_number_google_answer(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_GOOGLE, WRONG_NUMBER_ANSWER);
}

static void club_life_wrong_number_google_alert(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_GOOGLE, WRONG_NUMBER_ALERT);
}

static void club_life_wrong_number_google_show(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_GOOGLE, WRONG_NUMBER_SHOW);
}

static void club_life_wrong_number_facebook_answer(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_FACEBOOK, WRONG_NUMBER_ANSWER);
}

static void club_life_wrong_number_facebook_alert(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_FACEBOOK, WRONG_NUMBER_ALERT);
}

static void club_life_wrong_number_facebook_show(ctest_t *test) {
    wrong_number_run(test, CLUB_LIFE_TWINS_FACEBOOK, WRONG_NUMBER_SHOW);
}

CTEST_SUITE("club_life_wrong_number",
            {"telegram_answer", club_life_wrong_number_telegram_answer},
            {"telegram_alert", club_life_wrong_number_telegram_alert},
            {"telegram_show", club_life_wrong_number_telegram_show},
            {"google_answer", club_life_wrong_number_google_answer},
            {"google_alert", club_life_wrong_number_google_alert},
            {"google_show", club_life_wrong_number_google_show},
            {"facebook_answer", club_life_wrong_number_facebook_answer},
            {"facebook_alert", club_life_wrong_number_facebook_alert},
            {"facebook_show", club_life_wrong_number_facebook_show})
