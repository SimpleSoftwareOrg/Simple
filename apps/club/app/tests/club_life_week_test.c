#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum {
    WEEK_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE,
    WEEK_CHANNEL = 3,
    WEEK_GENERAL_CALLS = 14,
    WEEK_NIGHTS = 5,
    WEEK_MOVED = 2,
    WEEK_CANCELLED = 3,
    WEEK_RENAMED = 4,
    WEEK_TUESDAY = 4,
    WEEK_SUNDAY = 9,
    WEEK_SYNC_S = 60,
    WEEK_BODY_BYTES = 1024,
    WEEK_NOON_AFTER_START_S = 7200,
    WEEK_LATE_S = 60
};

typedef struct week_left {
    uint32_t days;
    const char *summary;
    const char *title;
    uint32_t starts;
    const char *picture;
    const char *page;
} week_left;

static const char *const week_pictures[WEEK_NIGHTS + 1] = {NULL, "one.jpg", "two.jpg", "three.jpg", "four.jpg", "five.jpg"};
static const week_left week_first = {4, "Night 01\\u000a\\u000aLoud\\u000a\\u000aLineup: Band 01", "Night 01", 20, "one.jpg", "night-01-01-20"};
static const week_left week_moved = {7, "Night 02\\u000a\\u000aLoud\\u000a\\u000aLineup: Band 02", "Night 02", 23, "two.jpg", "night-02-01-23"};
static const week_left week_renamed = {7, "The Long Night\\u000a\\u000aLoud\\u000a\\u000aLineup: Band 04", "The Long Night", 23, "four.jpg",
                                       "the-long-night-01-23"};
static const week_left week_last = {8, "Night 05\\u000a\\u000aLoud\\u000a\\u000aLineup: Band 05", "Night 05", 24, "five.jpg", "night-05-01-24"};
static char week_body[WEEK_BODY_BYTES];

static const char *week_body_of(const week_left *left) {
    static const char ten[] = "{\"hours\":10,\"minutes\":0,\"seconds\":0,\"nanos\":0}";
    (void)snprintf(week_body, sizeof week_body,
                   "{\"languageCode\":\"en\",\"summary\":\"%s\",\"topicType\":\"EVENT\",\"event\":{\"title\":\"%s\",\"schedule\":{"
                   "\"startDate\":{\"year\":2027,\"month\":1,\"day\":%u},\"startTime\":%s,"
                   "\"endDate\":{\"year\":2027,\"month\":1,\"day\":%u},\"endTime\":%s}},"
                   "\"media\":[{\"mediaFormat\":\"PHOTO\",\"sourceUrl\":\"https://media.club.example/events/%s\"}],"
                   "\"callToAction\":{\"actionType\":\"LEARN_MORE\",\"url\":\"https://club.example/events/%s/\"}}",
                   left->summary, left->title, (unsigned)left->starts, ten, (unsigned)(left->starts + 1u), ten, left->picture, left->page);
    return week_body;
}

static void week_check_left(ctest_t *test, uint32_t number, const week_left *left) {
    const club_life_google_post *made = &club_life_google.made[number];
    int64_t noon = HOSTSIM_WALL_START + (int64_t)left->days * CLUB_LIFE_DAY_S + WEEK_NOON_AFTER_START_S;
    CHECK_EQ_STR(test, made->body, week_body_of(left));
    CHECK(test, made->wall_s >= noon && made->wall_s <= noon + WEEK_LATE_S);
}

static bool week_run_past_noon(uint32_t days) {
    int64_t eleven = HOSTSIM_WALL_START + (int64_t)days * CLUB_LIFE_DAY_S + WEEK_NOON_AFTER_START_S - CLUB_LIFE_HOUR_S;
    int64_t quiet_s = eleven - club_life_wall();
    if (quiet_s > 0) hostsim_advance(&club_sim_host, (uint64_t)quiet_s * 1000u);
    return club_life_pass(2u * CLUB_LIFE_HOUR_S);
}

static bool week_run_on(void) {
    for (uint32_t days = WEEK_TUESDAY; days <= WEEK_SUNDAY; days++) {
        if (!week_run_past_noon(days)) return false;
    }
    return true;
}

static bool week_sync(void) {
    return club_life_call("sync", "\"action\":\"run\"") && club_life_pass(WEEK_SYNC_S);
}

static bool week_approve(uint32_t number) {
    char post[CLUB_LIFE_POST_CHARS];
    return club_life_event_post(number, WEEK_CHANNEL, "en", post) && club_life_approve(post);
}

static void week_approved_on_friday(ctest_t *test) {
    CHECK(test, club_life_start(WEEK_HAS));
    for (uint32_t number = 0; number < WEEK_GENERAL_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_google_setup());
    for (uint32_t number = 1; number <= WEEK_NIGHTS; number++) {
        club_order_world_picture(number, week_pictures[number]);
        club_order_world_set(number, 0, "published");
    }
    CHECK(test, week_sync());
    for (uint32_t number = 1; number <= WEEK_NIGHTS; number++) {
        CHECK(test, week_approve(number));
    }
}

static void week_changed_on_monday(ctest_t *test) {
    CHECK(test, week_run_past_noon(1) && week_run_past_noon(2) && week_run_past_noon(3));
    CHECK_EQ_U64(test, club_life_google.posts, 0);
    club_order_world_set(WEEK_MOVED, 1, "published");
    club_order_world_set(WEEK_CANCELLED, 0, "cancelled");
    club_order_world_name(WEEK_RENAMED, "The Long Night");
    CHECK(test, week_sync());
}

static void week_check_waits(ctest_t *test, uint32_t number) {
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_event_post(number, WEEK_CHANNEL, "en", post));
    CHECK(test, club_life_told("\"action\":\"waiting\"", post));
    CHECK(test, club_life_told("\"action\":\"alerts\"", post));
}

static void club_life_week_changed_nights_leave_as_they_are_now(ctest_t *test) {
    uint32_t gone = 1;
    week_approved_on_friday(test);
    week_changed_on_monday(test);
    CHECK(test, week_approve(WEEK_MOVED));
    CHECK(test, week_approve(WEEK_RENAMED));
    CHECK(test, !week_approve(WEEK_CANCELLED));
    CHECK(test, week_run_on());
    CHECK_EQ_U64(test, club_life_google.posts, 4);
    week_check_left(test, 0, &week_first);
    week_check_left(test, 1, &week_moved);
    week_check_left(test, 2, &week_renamed);
    week_check_left(test, 3, &week_last);
    CHECK(test, club_life_list_count("alerts", "kind=post_gone", &gone));
    CHECK_EQ_U64(test, gone, 0);
}

static void club_life_week_changed_nights_wait_for_a_new_approval(ctest_t *test) {
    week_approved_on_friday(test);
    week_changed_on_monday(test);
    week_check_waits(test, WEEK_MOVED);
    week_check_waits(test, WEEK_RENAMED);
    CHECK(test, week_run_on());
    CHECK_EQ_U64(test, club_life_google.posts, 2);
    week_check_left(test, 0, &week_first);
    week_check_left(test, 1, &week_last);
}

CTEST_SUITE("club_life_week",
            {"changed_nights_leave_as_they_are_now", club_life_week_changed_nights_leave_as_they_are_now},
            {"changed_nights_wait_for_a_new_approval", club_life_week_changed_nights_wait_for_a_new_approval})
