#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { TWO_HALF_MINUTES = 30, TWO_ARGUMENTS = 128, TWO_ADVICE_ROWS = 16 };

typedef struct club_life_two_alerts_seen {
    uint32_t looking;
    uint32_t settled;
    uint32_t wrong;
} club_life_two_alerts_seen;

typedef struct club_life_two_alerts_list {
    uint32_t count;
    char rows[TWO_ADVICE_ROWS][CLUB_LIFE_ADVICE_BYTES];
} club_life_two_alerts_list;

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

static const char *club_life_two_alerts_take(club_life_two_alerts_list *list, const char *start, bool *good) {
    const char *end = strstr(start, "\\u000a");
    size_t length = end == NULL ? strlen(start) : (size_t)(end - start);
    if (list->count >= TWO_ADVICE_ROWS || length >= CLUB_LIFE_ADVICE_BYTES) {
        *good = false;
        return NULL;
    }
    memcpy(list->rows[list->count], start, length);
    list->rows[list->count][length] = '\0';
    list->count++;
    return end;
}

static bool club_life_two_alerts_load(club_life_two_alerts_list *list) {
    static const char marker[] = "\\u000aalert kind=";
    const char *place;
    bool good = true;
    list->count = 0u;
    if (!club_life_call("posting", "\"action\":\"alerts\"")) return false;
    place = strstr(club_life_reply(), marker);
    while (place != NULL) {
        const char *next = club_life_two_alerts_take(list, place + strlen("\\u000a"), &good);
        if (!good) return false;
        place = next == NULL ? NULL : strstr(next, marker);
    }
    return true;
}

static const char *club_life_two_alerts_find(const club_life_two_alerts_list *list, const char *kind) {
    for (uint32_t index = 0; index < list->count; index++) {
        if (strstr(list->rows[index], kind) != NULL) return list->rows[index];
    }
    return NULL;
}

static bool club_life_two_alerts_asks_for(const club_life_two_alerts_list *list, const char *pub) {
    const char *row = club_life_two_alerts_find(list, " kind=pub_wait ");
    if (row == NULL) row = club_life_two_alerts_find(list, " kind=unknown_gave_up ");
    return row != NULL && strstr(row, " action=resolve ") != NULL && strstr(row, pub) != NULL;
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
    static club_life_two_alerts_list list;
    const char *row;
    bool says_so;
    if (!club_life_two_alerts_load(&list)) return false;
    row = club_life_two_alerts_find(&list, " kind=approval_lost ");
    if (row == NULL || !club_life_two_alerts_names_no_call(row)) return false;
    says_so = strstr(row, "Simple is still looking whether the post is online, until about ") != NULL;
    if (looks) return says_so && list.count == 1u;
    return !says_so && club_life_two_alerts_points(row, pub) && list.count == 2u && club_life_two_alerts_asks_for(&list, pub);
}

static club_life_two_alerts_seen club_life_two_alerts_watch(void) {
    club_life_two_alerts_seen seen = {0};
    char pub[CLUB_LIFE_POST_CHARS];
    for (uint32_t minute = 0; minute < TWO_HALF_MINUTES; minute++) {
        bool looks = club_life_two_alerts_pub(pub) && club_life_two_alerts_resolve_looks(pub);
        if (looks) seen.looking++;
        if (!looks) seen.settled++;
        if (!club_life_two_alerts_are_right(pub, looks)) seen.wrong++;
        if (!club_life_pass(CLUB_LIFE_TWINS_MINUTE_S)) break;
    }
    return seen;
}

static void club_life_two_alerts_begin(ctest_t *test, uint8_t channel, bool (*change)(uint32_t number), uint32_t start) {
    CHECK(test, club_life_twins_open(channel) && club_life_twins_last_week());
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    CHECK(test, club_life_twins_plan_in(CLUB_LIFE_THIS_WEEK, CLUB_LIFE_TWINS_MINUTE_S));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && change(CLUB_LIFE_THIS_WEEK));
    if (start > 0u) CHECK(test, club_life_pass((uint64_t)start * CLUB_LIFE_TWINS_MINUTE_S));
}

static void club_life_two_alerts_run(ctest_t *test, uint8_t channel, bool (*change)(uint32_t number), uint32_t start) {
    club_life_two_alerts_seen seen;
    club_life_two_alerts_begin(test, channel, change, start);
    seen = club_life_two_alerts_watch();
    CHECK_EQ_U64(test, seen.looking + seen.settled, TWO_HALF_MINUTES);
    CHECK(test, seen.settled > 0u);
    if (start == 0u || channel == CLUB_LIFE_TWINS_TELEGRAM) {
        CHECK(test, (seen.looking > 0u) == (channel != CLUB_LIFE_TWINS_TELEGRAM));
    }
    CHECK_EQ_U64(test, seen.wrong, 0);
}

static void club_life_two_alerts_telegram_renamed_first(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_TELEGRAM, club_life_twins_rename, 0u);
}

static void club_life_two_alerts_telegram_renamed_second(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_TELEGRAM, club_life_twins_rename, TWO_HALF_MINUTES);
}

static void club_life_two_alerts_google_renamed_first(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_GOOGLE, club_life_twins_rename, 0u);
}

static void club_life_two_alerts_google_renamed_second(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_GOOGLE, club_life_twins_rename, TWO_HALF_MINUTES);
}

static void club_life_two_alerts_facebook_renamed_first(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_FACEBOOK, club_life_twins_rename, 0u);
}

static void club_life_two_alerts_facebook_renamed_second(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_FACEBOOK, club_life_twins_rename, TWO_HALF_MINUTES);
}

static void club_life_two_alerts_telegram_moved_first(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_TELEGRAM, club_life_twins_move, 0u);
}

static void club_life_two_alerts_telegram_moved_second(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_TELEGRAM, club_life_twins_move, TWO_HALF_MINUTES);
}

static void club_life_two_alerts_google_moved_first(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_GOOGLE, club_life_twins_move, 0u);
}

static void club_life_two_alerts_google_moved_second(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_GOOGLE, club_life_twins_move, TWO_HALF_MINUTES);
}

static void club_life_two_alerts_facebook_moved_first(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_FACEBOOK, club_life_twins_move, 0u);
}

static void club_life_two_alerts_facebook_moved_second(ctest_t *test) {
    club_life_two_alerts_run(test, CLUB_LIFE_TWINS_FACEBOOK, club_life_twins_move, TWO_HALF_MINUTES);
}

CTEST_SUITE("club_life_two_alerts",
            {"telegram_renamed_first", club_life_two_alerts_telegram_renamed_first},
            {"telegram_renamed_second", club_life_two_alerts_telegram_renamed_second},
            {"google_renamed_first", club_life_two_alerts_google_renamed_first},
            {"google_renamed_second", club_life_two_alerts_google_renamed_second},
            {"facebook_renamed_first", club_life_two_alerts_facebook_renamed_first},
            {"facebook_renamed_second", club_life_two_alerts_facebook_renamed_second},
            {"telegram_moved_first", club_life_two_alerts_telegram_moved_first},
            {"telegram_moved_second", club_life_two_alerts_telegram_moved_second},
            {"google_moved_first", club_life_two_alerts_google_moved_first},
            {"google_moved_second", club_life_two_alerts_google_moved_second},
            {"facebook_moved_first", club_life_two_alerts_facebook_moved_first},
            {"facebook_moved_second", club_life_two_alerts_facebook_moved_second})
