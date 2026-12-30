#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_qb_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "QB", true);
}

static void t_weekly_qb_call(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 24u, 16u, 'c', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_ok(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 20u, 20u, 'l', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_refused(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 18u, 22u, 'f', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_lost(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 19u, 21u, 'x', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_lost_done(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 19u, 21u, 'y', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 26u, 14u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 19u, 21u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_sched_now(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 26u, 14u, 'p', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 25u, 15u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 25u, 15u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 23u, 17u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 22u, 18u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 26u, 14u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_nb_ok(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 24u, 16u, 'N', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_nb_wd(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 24u, 16u, 'X', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 21u, 19u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_sched_anew(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 20u, 20u, 'L', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 18u, 22u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 18u, 22u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 20u, 20u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 25u, 15u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 20u, 20u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 19u, 21u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 18u, 22u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_svc_pause(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"QB", 24u, 16u, '^', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qb_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "QB", "baerYBM");
}

static void t_weekly_qb_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "QB", "KAuGUJ-");
}

CTEST_SUITE("posting_walk_weekly_qb",
            {"qb_base", t_weekly_qb_base},
            {"qb_call", t_weekly_qb_call},
            {"qb_ok", t_weekly_qb_ok},
            {"qb_refused", t_weekly_qb_refused},
            {"qb_lost", t_weekly_qb_lost},
            {"qb_lost_done", t_weekly_qb_lost_done},
            {"qb_show", t_weekly_qb_show},
            {"qb_withdraw", t_weekly_qb_withdraw},
            {"qb_sched_now", t_weekly_qb_sched_now},
            {"qb_no_edit", t_weekly_qb_no_edit},
            {"qb_no_del", t_weekly_qb_no_del},
            {"qb_begins", t_weekly_qb_begins},
            {"qb_over", t_weekly_qb_over},
            {"qb_restart", t_weekly_qb_restart},
            {"qb_nb_ok", t_weekly_qb_nb_ok},
            {"qb_nb_wd", t_weekly_qb_nb_wd},
            {"qb_manual", t_weekly_qb_manual},
            {"qb_sched_anew", t_weekly_qb_sched_anew},
            {"qb_place_chg", t_weekly_qb_place_chg},
            {"qb_place_del", t_weekly_qb_place_del},
            {"qb_ban_word", t_weekly_qb_ban_word},
            {"qb_no_prices", t_weekly_qb_no_prices},
            {"qb_switch_pub", t_weekly_qb_switch_pub},
            {"qb_short_lim", t_weekly_qb_short_lim},
            {"qb_quiet_day", t_weekly_qb_quiet_day},
            {"qb_svc_pause", t_weekly_qb_svc_pause},
            {"qb_zero_0", t_weekly_qb_zero_0},
            {"qb_zero_1", t_weekly_qb_zero_1})
