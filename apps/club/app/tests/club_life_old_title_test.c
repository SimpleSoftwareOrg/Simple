#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { TITLE_LONG_S = 2700, TITLE_HOURS = 24 };

typedef struct club_life_old_title_case {
    uint8_t channel;
    const char *message;
} club_life_old_title_case;

static bool club_life_old_title_settled(const club_life_old_title_case *story) {
    if (!club_life_twins_open(story->channel) || !club_life_twins_last_week()) return false;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    if (!club_life_twins_plan_in(CLUB_LIFE_THIS_WEEK, CLUB_LIFE_TWINS_MINUTE_S)) return false;
    if (!club_life_pass(CLUB_LIFE_TWINS_SOON_S) || !club_life_twins_rename(CLUB_LIFE_THIS_WEEK)) return false;
    if (!club_life_pass(TITLE_LONG_S) || !club_life_advice_names(CLUB_LIFE_THIS_WEEK)) return false;
    club_life_twins_well();
    return club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", story->message) && club_life_pass(CLUB_LIFE_TWINS_MINUTE_S);
}

static bool club_life_old_title_is_told(void) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    if (club_life_advice_open() != 1u || !club_life_advice_names(CLUB_LIFE_THIS_WEEK)) return false;
    return club_life_advice_row(0, row) && strstr(row, " do=") != NULL;
}

static void club_life_old_title_run(ctest_t *test, const club_life_old_title_case *story) {
    uint32_t quiet_hours = 0;
    CHECK(test, club_life_old_title_settled(story));
    CHECK(test, club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
    for (uint32_t hour = 0; hour < TITLE_HOURS; hour++) {
        if (!club_life_old_title_is_told()) quiet_hours++;
        CHECK(test, club_life_twins_quiet(CLUB_LIFE_HOUR_S));
    }
    CHECK_EQ_U64(test, quiet_hours, 0);
}

static const club_life_old_title_case club_life_old_title_telegram = {CLUB_LIFE_TWINS_TELEGRAM, ",\"message\":\"43\""};
static const club_life_old_title_case club_life_old_title_google = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live2\""};
static const club_life_old_title_case club_life_old_title_facebook = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9002\""};

static void club_life_old_title_telegram_is_told_until_it_is_right(ctest_t *test) {
    club_life_old_title_run(test, &club_life_old_title_telegram);
}

static void club_life_old_title_google_is_told_until_it_is_right(ctest_t *test) {
    club_life_old_title_run(test, &club_life_old_title_google);
}

static void club_life_old_title_facebook_is_told_until_it_is_right(ctest_t *test) {
    club_life_old_title_run(test, &club_life_old_title_facebook);
}

static void club_life_old_title_google_without_a_number_is_told_too(ctest_t *test) {
    static const club_life_old_title_case story = {CLUB_LIFE_TWINS_GOOGLE, ""};
    club_life_old_title_run(test, &story);
}

static void club_life_old_title_facebook_without_a_number_is_told_too(ctest_t *test) {
    static const club_life_old_title_case story = {CLUB_LIFE_TWINS_FACEBOOK, ""};
    club_life_old_title_run(test, &story);
}

CTEST_SUITE("club_life_old_title",
            {"telegram_is_told_until_it_is_right", club_life_old_title_telegram_is_told_until_it_is_right},
            {"google_is_told_until_it_is_right", club_life_old_title_google_is_told_until_it_is_right},
            {"facebook_is_told_until_it_is_right", club_life_old_title_facebook_is_told_until_it_is_right},
            {"google_without_a_number_is_told_too", club_life_old_title_google_without_a_number_is_told_too},
            {"facebook_without_a_number_is_told_too", club_life_old_title_facebook_without_a_number_is_told_too})
