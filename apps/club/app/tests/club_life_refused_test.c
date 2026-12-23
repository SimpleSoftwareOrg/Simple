#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { REFUSED_SETTLE_S = 300, REFUSED_LONG_S = 2700, REFUSED_DAYS = 3, REFUSED_STEPS = 5 };

typedef struct refused_case {
    uint8_t channel;
    bool cancelled;
    bool for_ever;
} refused_case;

static bool refused_days(uint32_t days) {
    for (uint32_t day = 0; day < days; day++) {
        if (!club_life_twins_quiet(CLUB_LIFE_DAY_S)) return false;
    }
    return club_life_twins_restart() && club_life_pass(REFUSED_LONG_S);
}

static bool refused_takes_down(const refused_case *story) {
    char post[CLUB_LIFE_POST_CHARS];
    if (story->cancelled) return club_life_twins_cancel(CLUB_LIFE_THIS_WEEK);
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_withdraw(post);
}

static void refused_bring(ctest_t *test, const refused_case *story) {
    CHECK(test, club_life_twins_open(story->channel) && club_life_twins_last_week());
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(REFUSED_SETTLE_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK));
    club_life_twins_refuse_deletes(true);
    CHECK(test, refused_takes_down(story) && club_life_pass(REFUSED_SETTLE_S));
    club_life_twins_refuse_deletes(story->for_ever);
}

static void refused_one_alert(ctest_t *test, const refused_case *story) {
    static const char *const kinds[] = {"pub_attention", "channel_halted"};
    uint32_t allowed = story->for_ever ? 1u : 2u;
    CHECK(test, club_life_advice_only(kinds, allowed));
    CHECK_EQ_U64(test, club_life_advice_open(), 1);
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_advice_follow_all(REFUSED_STEPS, false));
}

static void refused_run(ctest_t *test, const refused_case *story) {
    refused_bring(test, story);
    CHECK(test, refused_days(REFUSED_DAYS));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    refused_one_alert(test, story);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK(test, refused_days(1));
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    if (story->cancelled) return;
    CHECK(test, club_life_twins_edit(CLUB_LIFE_THIS_WEEK, "After all Band 02") && club_life_twins_now(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_pass(REFUSED_SETTLE_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
}

static void club_life_refused_telegram_withdrawn(ctest_t *test) {
    static const refused_case story = {.channel = CLUB_LIFE_TWINS_TELEGRAM, .cancelled = false, .for_ever = false};
    refused_run(test, &story);
}

static void club_life_refused_telegram_withdrawn_and_never_allowed(ctest_t *test) {
    static const refused_case story = {.channel = CLUB_LIFE_TWINS_TELEGRAM, .cancelled = false, .for_ever = true};
    refused_run(test, &story);
}

static void club_life_refused_telegram_event_cancelled(ctest_t *test) {
    static const refused_case story = {.channel = CLUB_LIFE_TWINS_TELEGRAM, .cancelled = true, .for_ever = false};
    refused_run(test, &story);
}

static void club_life_refused_google_withdrawn(ctest_t *test) {
    static const refused_case story = {.channel = CLUB_LIFE_TWINS_GOOGLE, .cancelled = false, .for_ever = false};
    refused_run(test, &story);
}

static void club_life_refused_google_event_cancelled(ctest_t *test) {
    static const refused_case story = {.channel = CLUB_LIFE_TWINS_GOOGLE, .cancelled = true, .for_ever = false};
    refused_run(test, &story);
}

static void club_life_refused_facebook_withdrawn(ctest_t *test) {
    static const refused_case story = {.channel = CLUB_LIFE_TWINS_FACEBOOK, .cancelled = false, .for_ever = false};
    refused_run(test, &story);
}

static void club_life_refused_facebook_event_cancelled(ctest_t *test) {
    static const refused_case story = {.channel = CLUB_LIFE_TWINS_FACEBOOK, .cancelled = true, .for_ever = false};
    refused_run(test, &story);
}

CTEST_SUITE("club_life_refused",
            {"telegram_withdrawn", club_life_refused_telegram_withdrawn},
            {"telegram_withdrawn_and_never_allowed", club_life_refused_telegram_withdrawn_and_never_allowed},
            {"telegram_event_cancelled", club_life_refused_telegram_event_cancelled},
            {"google_withdrawn", club_life_refused_google_withdrawn},
            {"google_event_cancelled", club_life_refused_google_event_cancelled},
            {"facebook_withdrawn", club_life_refused_facebook_withdrawn},
            {"facebook_event_cancelled", club_life_refused_facebook_event_cancelled})
