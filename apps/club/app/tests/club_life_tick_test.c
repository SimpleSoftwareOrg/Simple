#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_day.h"
#include "ctest/ctest.h"

enum { TICK_SETTLE_S = 5, TICK_CALL = 256, TICK_NIGHT = 2, TICK_EDITED = 3 };

static const char tick_form[] =
    "\"action\":\"rule_set\",\"kind\":\"route_form\",\"route_id\":3,\"channel\":3,\"parts\":[],\"date_style\":\"short\","
    "\"image_max\":1,\"variants\":[\"landscape-text\"]";
static const char tick_limits[] =
    "\"action\":\"channel_desc_set\",\"channel\":3,\"mode\":1,\"enabled\":true,\"langs\":[\"en\"],\"name\":\"google_posts\","
    "\"service\":3,\"outcome_class\":1,\"flags\":19,\"text_max_chars\":1400,\"caption_max_chars\":1400,\"image_min\":1,\"image_max\":1";
static const char tick_window[] = "\"action\":\"limits_set\",\"missed_limit_s\":3600,\"planning_window_days\":60";
static const char tick_zone[] =
    "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":3600,\"dst_offset_s\":7200,\"dst_start_month\":3,"
    "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1";
static const char tick_zone_back[] =
    "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
    "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1";
static const char tick_dated[] =
    "\"action\":\"rule_set\",\"kind\":\"route_form\",\"route_id\":3,\"channel\":3,\"parts\":[\"title\",\"date\"],"
    "\"date_style\":\"short\",\"image_max\":1,\"variants\":[\"landscape-text\"]";
static const char tick_channel_off[] =
    "\"action\":\"channel_set\",\"channel\":3,\"mode\":1,\"enabled\":false,\"lang_count\":1,\"name\":\"google_posts\"";
static const char tick_channel_on[] =
    "\"action\":\"channel_set\",\"channel\":3,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"google_posts\"";
static const char tick_waiting[] = "\"action\":\"waiting\"";

static bool tick_says(const char *words) {
    return strstr(club_life_reply(), words) != NULL;
}

static void tick_route_on(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES));
    CHECK(test, club_life_day_settings());
    for (uint32_t number = 1; number <= CLUB_LIFE_DAY_NIGHTS; number++) club_life_day_event(number);
    CHECK(test, club_life_day_sync());
    CHECK(test, club_life_day_step_three());
}

static uint32_t tick_shown(ctest_t *test, const char *words) {
    uint32_t count = 0;
    for (uint32_t number = 1; number <= CLUB_LIFE_DAY_NIGHTS; number++) {
        CHECK(test, club_life_day_show(number));
        if (tick_says(words)) count += 1u;
    }
    return count;
}

static bool tick_call_says(const char *call, const char *words) {
    return club_life_call("posting", call) && tick_says(words);
}

static bool tick_is_stale(uint32_t number) {
    return club_life_day_show(number) && tick_says("state: stale");
}

static void tick_edit(ctest_t *test, uint32_t number) {
    char post[CLUB_LIFE_POST_CHARS];
    char call[TICK_CALL];
    CHECK(test, club_life_day_post(number, post));
    (void)snprintf(call, sizeof call, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"Words of a person\"", post);
    CHECK(test, club_life_call("posting", call));
}

static void club_life_tick_first_route_says_how_many_drafts_come(ctest_t *test) {
    tick_route_on(test);
    CHECK(test, tick_says("Updated route.\\u000a23 new drafts are written in the next seconds."));
    CHECK(test, club_life_pass(TICK_SETTLE_S));
    CHECK(test, club_life_told(tick_waiting, "waiting: 23\\u000a"));
    CHECK(test, !tick_says("drafts_soon"));
    CHECK_EQ_U64(test, tick_shown(test, "state: draft\\u000a"), CLUB_LIFE_DAY_NIGHTS);
}

static void club_life_tick_new_form_leaves_no_row_that_vanishes(ctest_t *test) {
    tick_route_on(test);
    CHECK(test, club_life_pass(TICK_SETTLE_S) && club_life_call("posting", tick_form));
    CHECK(test, tick_says("23 drafts are written anew in the next seconds."));
    CHECK(test, club_life_call("posting", tick_waiting) && !tick_says("state=stale"));
    CHECK(test, club_life_pass(TICK_SETTLE_S));
    CHECK(test, club_life_told(tick_waiting, "waiting: 23\\u000a"));
    CHECK(test, !tick_says("drafts_soon") && !tick_says("state=stale"));
    CHECK_EQ_U64(test, tick_shown(test, "revision: 2\\u000a"), CLUB_LIFE_DAY_NIGHTS);
}

static void club_life_tick_new_limits_of_the_channel_do_not_wait_an_hour(ctest_t *test) {
    tick_route_on(test);
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 2));
    CHECK(test, club_life_call("posting", tick_limits));
    CHECK(test, tick_says("23 drafts are written anew in the next seconds."));
    CHECK(test, club_life_pass(TICK_SETTLE_S));
    CHECK_EQ_U64(test, tick_shown(test, "revision: 2\\u000a"), CLUB_LIFE_DAY_NIGHTS);
    CHECK(test, club_life_day_approve(TICK_NIGHT));
}

static void club_life_tick_counts_only_what_is_written(ctest_t *test) {
    tick_route_on(test);
    CHECK(test, club_life_pass(TICK_SETTLE_S));
    CHECK(test, club_life_day_approve(TICK_NIGHT));
    tick_edit(test, TICK_EDITED);
    CHECK(test, tick_call_says(tick_form, "21 drafts are written anew in the next seconds."));
    CHECK(test, club_life_pass(TICK_SETTLE_S));
    CHECK(test, tick_is_stale(TICK_NIGHT));
    CHECK(test, tick_is_stale(TICK_EDITED));
    CHECK(test, tick_says("Words of a person"));
    CHECK(test, club_life_call("posting", tick_form));
    CHECK(test, !tick_says("written"));
}

static void club_life_tick_new_zone_writes_what_it_says(ctest_t *test) {
    tick_route_on(test);
    CHECK(test, club_life_pass(TICK_SETTLE_S) && club_life_call("posting", tick_zone) && !tick_says("written"));
    CHECK(test, club_life_call("posting", tick_dated) && tick_says("23 drafts are written anew"));
    CHECK(test, club_life_pass(TICK_SETTLE_S) && club_life_call("posting", tick_zone_back));
    CHECK(test, tick_says("23 drafts are written anew in the next seconds."));
    CHECK(test, club_life_pass(TICK_SETTLE_S));
    CHECK_EQ_U64(test, tick_shown(test, "revision: 3\\u000a"), CLUB_LIFE_DAY_NIGHTS);
}

static void club_life_tick_wider_window_writes_the_one_it_says(ctest_t *test) {
    tick_route_on(test);
    club_life_day_event(CLUB_LIFE_DAY_FAR);
    CHECK(test, club_life_day_sync() && !club_life_day_show(CLUB_LIFE_DAY_FAR));
    CHECK(test, club_life_call("posting", tick_window));
    CHECK(test, tick_says("1 new draft is written in the next seconds."));
    CHECK(test, club_life_pass(TICK_SETTLE_S));
    CHECK(test, club_life_day_show(CLUB_LIFE_DAY_FAR) && tick_says("state: draft"));
}

static void tick_channel_off_over_events(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES));
    CHECK(test, club_life_day_settings());
    CHECK(test, club_life_day_step_three());
    CHECK(test, club_life_call("posting", tick_channel_off));
    for (uint32_t number = 1; number <= CLUB_LIFE_DAY_NIGHTS; number++) club_life_day_event(number);
    CHECK(test, club_life_day_sync());
    CHECK(test, !club_life_day_show(TICK_NIGHT));
}

static void club_life_tick_channel_switched_on_last_says_how_many(ctest_t *test) {
    tick_channel_off_over_events(test);
    CHECK(test, tick_call_says(tick_channel_on, "23 new drafts are written in the next seconds."));
    CHECK(test, club_life_pass(TICK_SETTLE_S));
    CHECK_EQ_U64(test, tick_shown(test, "state: draft\\u000a"), CLUB_LIFE_DAY_NIGHTS);
}

static void club_life_tick_restart_between_setting_and_drafts(ctest_t *test) {
    tick_route_on(test);
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES));
    CHECK(test, club_life_pass(2 * TICK_SETTLE_S));
    CHECK_EQ_U64(test, tick_shown(test, "state: draft\\u000a"), CLUB_LIFE_DAY_NIGHTS);
    CHECK(test, club_life_call("posting", tick_form));
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES));
    CHECK(test, club_life_pass(2 * TICK_SETTLE_S));
    CHECK_EQ_U64(test, tick_shown(test, "images: landscape-text\\u000a"), CLUB_LIFE_DAY_NIGHTS - 1u);
}

CTEST_SUITE("club_life_tick",
            {"first_route_says_how_many_drafts_come", club_life_tick_first_route_says_how_many_drafts_come},
            {"new_form_leaves_no_row_that_vanishes", club_life_tick_new_form_leaves_no_row_that_vanishes},
            {"new_limits_of_the_channel_do_not_wait_an_hour", club_life_tick_new_limits_of_the_channel_do_not_wait_an_hour},
            {"counts_only_what_is_written", club_life_tick_counts_only_what_is_written},
            {"new_zone_writes_what_it_says", club_life_tick_new_zone_writes_what_it_says},
            {"wider_window_writes_the_one_it_says", club_life_tick_wider_window_writes_the_one_it_says},
            {"channel_switched_on_last_says_how_many", club_life_tick_channel_switched_on_last_says_how_many},
            {"restart_between_setting_and_drafts", club_life_tick_restart_between_setting_and_drafts})
