#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/publications/publications.h"

enum {
    CLUB_ONTIME_LATE_MAX_MS = 5000,
    CLUB_ONTIME_SOON_S = 120,
    CLUB_ONTIME_HOUR_S = 3600,
    CLUB_ONTIME_DAY_S = 86400,
    CLUB_ONTIME_MONTH_S = 2592000,
    CLUB_ONTIME_SYSTEM = CLUB_POSTING + 1
};

typedef struct club_ontime_tally {
    uint32_t ticks;
    uint32_t missed;
} club_ontime_tally;

static void club_ontime_open(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_switch(true));
}

static void club_ontime_pass(ctest_t *test, uint32_t seconds) {
    CHECK(test, club_life_pass(seconds));
}

static void club_ontime_quiet(ctest_t *test, uint32_t seconds) {
    uint32_t run_s = seconds < CLUB_ONTIME_DAY_S ? seconds : CLUB_ONTIME_DAY_S;
    hostsim_advance(&club_sim_host, (uint64_t)(seconds - run_s) * 1000u);
    club_ontime_pass(test, run_s);
}

static void club_ontime_approved(ctest_t *test, const char *key, uint32_t start_s, char post[CLUB_LIFE_POST_CHARS]) {
    CHECK(test, club_life_compose(key, start_s, post));
    CHECK(test, club_life_approve(post));
}

static void club_ontime_schedule(ctest_t *test, const char *post, uint32_t after_s) {
    CHECK(test, club_life_schedule(post, after_s));
}

static int64_t club_ontime_late_ms(uint32_t send) {
    uint32_t bytes = 0;
    const publications_book *book = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.publications", &bytes);
    if (book == NULL || send >= book->count || send >= club_life_telegram.sends || send >= CLUB_LIFE_ASKED) return INT64_MIN;
    return club_life_telegram.asked[send].wall_ms - book->records[send].due_utc * 1000;
}

static void club_ontime_check_sent(ctest_t *test, uint32_t sends) {
    int64_t late_ms = club_ontime_late_ms(sends - 1u);
    bool inside = late_ms >= 0 && late_ms <= CLUB_ONTIME_LATE_MAX_MS;
    CHECK_EQ_U64(test, club_life_telegram.sends, sends);
    CHECK_EQ_I64(test, inside ? 0 : late_ms, 0);
}

static void club_ontime_t_a_post_after_a_quiet_time_leaves_on_time(ctest_t *test) {
    static const uint32_t quiet_s[] = {CLUB_ONTIME_HOUR_S, CLUB_ONTIME_HOUR_S, CLUB_ONTIME_HOUR_S, CLUB_ONTIME_DAY_S,
                                       CLUB_ONTIME_MONTH_S};
    static const char *const keys[] = {"hour-one", "hour-two", "hour-three", "quiet-day", "quiet-month"};
    static char post[CLUB_LIFE_POST_CHARS];
    club_ontime_open(test);
    for (uint32_t index = 0; index < 5u; index++) {
        club_ontime_quiet(test, quiet_s[index]);
        club_ontime_approved(test, keys[index], CLUB_ONTIME_DAY_S, post);
        club_ontime_schedule(test, post, CLUB_ONTIME_SOON_S);
        club_ontime_pass(test, 2u * CLUB_ONTIME_SOON_S);
        club_ontime_check_sent(test, index + 1u);
    }
    CHECK(test, club_sim_stopped());
}

static void club_ontime_t_four_posts_in_a_row_leave_on_time(ctest_t *test) {
    static const char *const keys[] = {"row-one", "row-two", "row-three", "row-four"};
    static char post[CLUB_LIFE_POST_CHARS];
    club_ontime_open(test);
    for (uint32_t index = 0; index < 4u; index++) {
        club_ontime_approved(test, keys[index], CLUB_ONTIME_DAY_S, post);
        club_ontime_schedule(test, post, 600u);
        club_ontime_pass(test, 900u);
        club_ontime_check_sent(test, index + 1u);
    }
    CHECK(test, club_sim_stopped());
}

static void club_ontime_t_a_moved_post_and_a_restart_keep_the_time(ctest_t *test) {
    static char post[CLUB_LIFE_POST_CHARS];
    club_ontime_open(test);
    club_ontime_pass(test, CLUB_ONTIME_DAY_S);
    club_ontime_approved(test, "moved", CLUB_ONTIME_DAY_S, post);
    club_ontime_schedule(test, post, 3u * CLUB_ONTIME_HOUR_S);
    club_ontime_pass(test, CLUB_ONTIME_HOUR_S);
    club_ontime_schedule(test, post, CLUB_ONTIME_SOON_S);
    club_ontime_pass(test, 2u * CLUB_ONTIME_SOON_S);
    club_ontime_check_sent(test, 1u);
    club_ontime_approved(test, "restarted", CLUB_ONTIME_DAY_S, post);
    club_ontime_pass(test, CLUB_ONTIME_HOUR_S);
    club_ontime_schedule(test, post, CLUB_ONTIME_SOON_S);
    CHECK(test, club_sim_stopped() && club_sim_again());
    club_ontime_pass(test, 2u * CLUB_ONTIME_SOON_S);
    club_ontime_check_sent(test, 2u);
    club_ontime_approved(test, "after-restart", CLUB_ONTIME_DAY_S, post);
    club_ontime_pass(test, CLUB_ONTIME_HOUR_S);
    club_ontime_schedule(test, post, CLUB_ONTIME_SOON_S);
    club_ontime_pass(test, 2u * CLUB_ONTIME_SOON_S);
    club_ontime_check_sent(test, 3u);
    CHECK(test, club_sim_stopped());
}

static void club_ontime_t_a_weekly_batch_leaves_on_time(ctest_t *test) {
    static const char *const keys[] = {"batch-one", "batch-two"};
    static char post[CLUB_LIFE_POST_CHARS];
    club_ontime_open(test);
    CHECK(test, club_life_call("posting", "\"action\":\"rule_set\",\"kind\":\"cadence\",\"channel\":10,"
                                 "\"lead_s\":86400,\"min_gap_s\":0,\"max_per_day\":1,\"pref_hour\":12,"
                                 "\"pref_minute\":0,\"quiet_weekdays\":0,\"forbid_prices\":false,\"order_rank\":0"));
    CHECK(test, club_life_call("posting", "\"action\":\"rule_set\",\"kind\":\"week_batch_add\",\"channel\":10"));
    for (uint32_t index = 0; index < 2u; index++) {
        club_ontime_pass(test, CLUB_ONTIME_HOUR_S);
        club_ontime_approved(test, keys[index], 2u * CLUB_ONTIME_DAY_S, post);
        club_ontime_pass(test, 2u * CLUB_ONTIME_DAY_S);
        club_ontime_check_sent(test, index + 1u);
    }
    CHECK(test, club_sim_stopped());
}

static bool club_ontime_count(void *context, const rawfile_record *rec) {
    club_ontime_tally *tally = context;
    if (rec->system != CLUB_ONTIME_SYSTEM) return true;
    if (rec->head.kind == EDITORIAL_CLOCK_TICK) tally->ticks++;
    if (rec->head.kind == EDITORIAL_POST_MISSED) tally->missed++;
    return true;
}

static void club_ontime_t_an_idle_club_stays_idle(ctest_t *test) {
    static char post[CLUB_LIFE_POST_CHARS];
    club_ontime_tally idle = {0};
    club_ontime_tally waiting = {0};
    club_ontime_open(test);
    club_ontime_approved(test, "far", 4u * CLUB_ONTIME_DAY_S, post);
    club_ontime_pass(test, CLUB_ONTIME_DAY_S);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_ontime_count, &idle), RAWFILE_OK);
    CHECK(test, idle.ticks >= 24u && idle.ticks <= 24u + 4u);
    CHECK(test, club_sim_again());
    club_ontime_schedule(test, post, 2u * CLUB_ONTIME_DAY_S);
    club_ontime_pass(test, 3u * CLUB_ONTIME_DAY_S);
    club_ontime_check_sent(test, 1u);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_ontime_count, &waiting), RAWFILE_OK);
    CHECK(test, waiting.ticks <= idle.ticks + 108u);
    CHECK_EQ_U64(test, waiting.missed, 0u);
}

static void club_ontime_t_a_day_with_one_post_costs_few_ticks(ctest_t *test) {
    static char post[33];
    club_ontime_tally before = {0};
    club_ontime_tally after = {0};
    club_ontime_open(test);
    club_ontime_approved(test, "one-day", 2u * CLUB_ONTIME_DAY_S, post);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_ontime_count, &before), RAWFILE_OK);
    CHECK(test, club_sim_again());
    club_ontime_schedule(test, post, CLUB_ONTIME_DAY_S / 2u);
    club_ontime_pass(test, CLUB_ONTIME_DAY_S);
    club_ontime_check_sent(test, 1u);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_ontime_count, &after), RAWFILE_OK);
    CHECK(test, after.ticks - before.ticks >= 47u && after.ticks - before.ticks <= 74u);
}

CTEST_SUITE("club_posting_ontime",
            {"a_post_after_a_quiet_time_leaves_on_time", club_ontime_t_a_post_after_a_quiet_time_leaves_on_time},
            {"four_posts_in_a_row_leave_on_time", club_ontime_t_four_posts_in_a_row_leave_on_time},
            {"a_moved_post_and_a_restart_keep_the_time", club_ontime_t_a_moved_post_and_a_restart_keep_the_time},
            {"a_day_with_one_post_costs_few_ticks", club_ontime_t_a_day_with_one_post_costs_few_ticks},
            {"a_weekly_batch_leaves_on_time", club_ontime_t_a_weekly_batch_leaves_on_time},
            {"an_idle_club_stays_idle", club_ontime_t_an_idle_club_stays_idle})
