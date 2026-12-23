#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { TWO_MINUTES = 60, TWO_ARGUMENTS = 128 };

typedef struct club_life_two_alerts_seen {
    uint32_t looking;
    uint32_t settled;
    uint32_t wrong;
} club_life_two_alerts_seen;

static bool club_life_two_alerts_pub(char pub[CLUB_LIFE_POST_CHARS]) {
    static const char before[] = "\\u000apub ";
    memset(pub, 0, CLUB_LIFE_POST_CHARS);
    if (!club_life_twins_show(CLUB_LIFE_THIS_WEEK, before)) return false;
    memcpy(pub, strstr(club_life_reply(), before) + strlen(before), CLUB_LIFE_POST_CHARS - 1u);
    return true;
}

static bool club_life_two_alerts_resolve_looks(const char *pub) {
    char arguments[TWO_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"resolve\",\"pub_id\":\"%s\"", pub);
    return !club_life_call("posting", arguments) && strstr(club_life_reply(), "Simple is still looking") != NULL;
}

static bool club_life_two_alerts_find(const char *kind, char row[CLUB_LIFE_ADVICE_BYTES]) {
    for (uint32_t index = 0; club_life_advice_row(index, row); index++) {
        if (strstr(row, kind) != NULL) return true;
    }
    return false;
}

static bool club_life_two_alerts_asks_for(const char *pub) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    if (!club_life_two_alerts_find(" kind=pub_wait ", row) && !club_life_two_alerts_find(" kind=unknown_gave_up ", row)) return false;
    return strstr(row, " action=resolve ") != NULL && strstr(row, pub) != NULL;
}

static bool club_life_two_alerts_points(const char *row, const char *pub) {
    static const char before[] = "first settle whether the post is online: see the alert with pub_id=";
    const char *place = strstr(row, before);
    return place != NULL && strncmp(place + strlen(before), pub, strlen(pub)) == 0;
}

static bool club_life_two_alerts_names_no_call(const char *row) {
    static const char *const calls[] = {"action=resolve", "action=edit",  "action=approve", "action=schedule", "action=withdraw",
                                        "call resolve",   "call edit",    "call approve",   "call schedule",   "call withdraw"};
    for (size_t index = 0; index < sizeof calls / sizeof calls[0]; index++) {
        if (strstr(row, calls[index]) != NULL) return false;
    }
    return true;
}

static bool club_life_two_alerts_are_right(const char *pub, bool looks) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    bool says_so;
    if (!club_life_two_alerts_find(" kind=approval_lost ", row) || !club_life_two_alerts_names_no_call(row)) return false;
    says_so = strstr(row, "Simple is still looking whether the post is online, until about ") != NULL;
    if (looks) return says_so && club_life_advice_open() == 1u;
    return !says_so && club_life_two_alerts_points(row, pub) && club_life_advice_open() == 2u && club_life_two_alerts_asks_for(pub);
}

static club_life_two_alerts_seen club_life_two_alerts_watch(void) {
    club_life_two_alerts_seen seen = {0};
    char pub[CLUB_LIFE_POST_CHARS];
    for (uint32_t minute = 0; minute < TWO_MINUTES; minute++) {
        bool looks = club_life_two_alerts_pub(pub) && club_life_two_alerts_resolve_looks(pub);
        if (looks) seen.looking++;
        if (!looks) seen.settled++;
        if (!club_life_two_alerts_are_right(pub, looks)) seen.wrong++;
        if (!club_life_pass(CLUB_LIFE_TWINS_MINUTE_S)) break;
    }
    return seen;
}

static void club_life_two_alerts_run(ctest_t *test, uint8_t channel, bool (*change)(uint32_t number)) {
    club_life_two_alerts_seen seen;
    CHECK(test, club_life_twins_open(channel) && club_life_twins_last_week());
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    CHECK(test, club_life_twins_plan_in(CLUB_LIFE_THIS_WEEK, CLUB_LIFE_TWINS_MINUTE_S));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && change(CLUB_LIFE_THIS_WEEK));
    seen = club_life_two_alerts_watch();
    CHECK_EQ_U64(test, seen.looking + seen.settled, TWO_MINUTES);
    CHECK(test, seen.settled > 0u);
    CHECK(test, (seen.looking > 0u) == (channel != CLUB_LIFE_TWINS_TELEGRAM));
    CHECK_EQ_U64(test, seen.wrong, 0);
}

static void club_life_two_alerts_telegram_renamed(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_TELEGRAM, club_life_twins_rename);
}

static void club_life_two_alerts_google_renamed(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_GOOGLE, club_life_twins_rename);
}

static void club_life_two_alerts_facebook_renamed(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_FACEBOOK, club_life_twins_rename);
}

static void club_life_two_alerts_telegram_moved(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_TELEGRAM, club_life_twins_move);
}

static void club_life_two_alerts_google_moved(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_GOOGLE, club_life_twins_move);
}

static void club_life_two_alerts_facebook_moved(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_FACEBOOK, club_life_twins_move);
}

CTEST_SUITE("club_life_two_alerts",
            {"telegram_renamed", club_life_two_alerts_telegram_renamed},
            {"google_renamed", club_life_two_alerts_google_renamed},
            {"facebook_renamed", club_life_two_alerts_facebook_renamed},
            {"telegram_moved", club_life_two_alerts_telegram_moved},
            {"google_moved", club_life_two_alerts_google_moved},
            {"facebook_moved", club_life_two_alerts_facebook_moved})
