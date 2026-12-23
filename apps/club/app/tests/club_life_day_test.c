#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_day.h"
#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum {
    DAY_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES,
    DAY_ANSWER = 16384,
    DAY_MOVED = 3,
    DAY_CANCELLED = 9
};

static char day_before[2][DAY_ANSWER];
static char day_words[128];

static const char *const day_pages[2] = {"\"action\":\"waiting\"", "\"action\":\"waiting\",\"offset\":16"};
static const char *const day_quiet_groups[] = {"held_batches count=0", "publications_wait count=0", "unknown count=0",
                                               "manual_packs count=0", "desk_runs count=0", "channels_halted count=0",
                                               "posts_missed count=0", "plans_lost count=0"};

static const char *const day_no_alert[] = {"kind=post_missed", "kind=approval_lost", "kind=channel_halted", "kind=week_batch_incomplete"};

static void day_one(ctest_t *test) {
    CHECK(test, club_life_start(DAY_HAS));
    CHECK(test, club_life_day_one());
}

static void day_nothing_left(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_google.posts + club_life_google.tokens + club_life_google.others, 0);
    CHECK_EQ_U64(test, club_life_telegram.sends + club_life_telegram.others, 0);
}

static void day_every_draft(ctest_t *test) {
    for (uint32_t number = 1; number <= CLUB_LIFE_DAY_NIGHTS; number++) {
        CHECK(test, club_life_day_reads(number, "draft"));
    }
}

static void day_views_count(ctest_t *test, uint32_t drafts) {
    (void)snprintf(day_words, sizeof day_words, "waiting: %u\\u000a", (unsigned)drafts);
    CHECK(test, club_life_told(day_pages[0], day_words));
    for (uint32_t kind = 0; kind < sizeof day_no_alert / sizeof day_no_alert[0]; kind++) {
        uint32_t rows = 1;
        CHECK(test, club_life_list_count("alerts", day_no_alert[kind], &rows));
        CHECK_EQ_U64(test, rows, 0);
    }
    CHECK(test, club_life_told("\"action\":\"waiting_all\"", "pictures_missing count=1 "));
    (void)snprintf(day_words, sizeof day_words, "drafts count=%u ", (unsigned)drafts - 1u);
    CHECK(test, club_life_told("\"action\":\"waiting_all\"", day_words));
    for (uint32_t group = 0; group < sizeof day_quiet_groups / sizeof day_quiet_groups[0]; group++) {
        CHECK(test, strstr(club_life_reply(), day_quiet_groups[group]) != NULL);
    }
}

static void club_life_day_every_event_has_its_draft(ctest_t *test) {
    day_one(test);
    day_every_draft(test);
    day_views_count(test, CLUB_LIFE_DAY_NIGHTS);
    CHECK(test, !club_life_day_reads(CLUB_LIFE_DAY_FAR, "draft"));
    CHECK(test, club_life_told("\"action\":\"where\",\"event_id\":\"e1000000000000000000000000000017\"",
                               "post_state=draft pub=none state=none channel=google_posts date=2027-02-19 20:00 title=Night 23"));
    CHECK(test, club_life_told("\"action\":\"chan_setup_show\",\"channel\":3",
                               "ch=3 mode=1 enabled=1 desc=1 service=3 route=1 ids=1 switch=0 halted=0"));
    CHECK(test, club_life_told("\"action\":\"setup_show\",\"section\":\"all\"",
                               "draft: an empty text, English, at most 1 picture, google before landscape-text"));
    day_nothing_left(test);
}

static void club_life_day_a_restart_changes_nothing(ctest_t *test) {
    day_one(test);
    for (uint32_t page = 0; page < 2; page++) {
        CHECK(test, club_life_call("posting", day_pages[page]));
        (void)snprintf(day_before[page], sizeof day_before[page], "%s", club_life_reply());
    }
    CHECK(test, club_life_restart(DAY_HAS));
    CHECK(test, club_life_day_sync());
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    for (uint32_t page = 0; page < 2; page++) {
        CHECK(test, club_life_call("posting", day_pages[page]));
        CHECK_EQ_STR(test, club_life_reply(), day_before[page]);
    }
    day_nothing_left(test);
}

static void club_life_day_moved_cancelled_and_added_late(ctest_t *test) {
    day_one(test);
    club_life_day_move(DAY_MOVED);
    club_order_world_set(DAY_CANCELLED, 0, "cancelled");
    club_life_day_event(CLUB_LIFE_DAY_LATE);
    CHECK(test, club_life_day_sync());
    CHECK(test, club_life_day_reads(DAY_MOVED, "draft"));
    CHECK(test, club_life_day_reads(CLUB_LIFE_DAY_LATE, "draft"));
    CHECK(test, !club_life_day_reads(DAY_CANCELLED, "draft"));
    CHECK(test, strstr(club_life_reply(), "\\u000astate: withdrawn\\u000a") != NULL);
    day_views_count(test, CLUB_LIFE_DAY_NIGHTS);
    day_nothing_left(test);
}

static void club_life_day_a_far_night_gets_its_draft_when_its_time_comes(ctest_t *test) {
    day_one(test);
    CHECK(test, !club_life_day_reads(CLUB_LIFE_DAY_FAR, "draft"));
    hostsim_advance(&club_sim_host, 2u * CLUB_LIFE_DAY_S * 1000u);
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK(test, club_life_day_reads(CLUB_LIFE_DAY_FAR, "draft"));
    day_nothing_left(test);
}

CTEST_SUITE("club_life_day",
            {"every_event_has_its_draft", club_life_day_every_event_has_its_draft},
            {"a_restart_changes_nothing", club_life_day_a_restart_changes_nothing},
            {"moved_cancelled_and_added_late", club_life_day_moved_cancelled_and_added_late},
            {"a_far_night_gets_its_draft_when_its_time_comes", club_life_day_a_far_night_gets_its_draft_when_its_time_comes})
