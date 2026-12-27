#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_known_valid(ctest_t *test) {
    posting_walk_weekly_check_known_table(test);
}

static void t_weekly_known_extra(ctest_t *test) {
    posting_walk_weekly_run_extra_known(test);
}

static void t_weekly_n_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "n", true);
}

static void t_weekly_n_call(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 22u, 18u, 'c', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_ok(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 18u, 22u, 'l', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_refused(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 16u, 24u, 'f', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_lost(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 17u, 23u, 'x', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_lost_done(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 17u, 23u, 'y', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 22u, 18u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 17u, 23u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 21u, 19u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 21u, 19u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 21u, 19u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 20u, 20u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 22u, 18u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 16u, 24u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 16u, 24u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 16u, 24u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 16u, 24u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 21u, 19u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 16u, 24u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 15u, 25u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 15u, 25u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_svc_pause(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 22u, 18u, '^', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_n_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "n", "baerpY");
}

static void t_weekly_n_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "n", "NXBMKL");
}

static void t_weekly_n_zero_2(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "n", "AuGUJ-");
}

CTEST_SUITE("posting_walk_weekly",
            {"known_table_valid", t_weekly_known_valid},
            {"known_extra_stories", t_weekly_known_extra},
            {"n_base", t_weekly_n_base},
            {"n_call", t_weekly_n_call},
            {"n_ok", t_weekly_n_ok},
            {"n_refused", t_weekly_n_refused},
            {"n_lost", t_weekly_n_lost},
            {"n_lost_done", t_weekly_n_lost_done},
            {"n_show", t_weekly_n_show},
            {"n_withdraw", t_weekly_n_withdraw},
            {"n_no_edit", t_weekly_n_no_edit},
            {"n_no_del", t_weekly_n_no_del},
            {"n_begins", t_weekly_n_begins},
            {"n_over", t_weekly_n_over},
            {"n_restart", t_weekly_n_restart},
            {"n_manual", t_weekly_n_manual},
            {"n_place_chg", t_weekly_n_place_chg},
            {"n_place_del", t_weekly_n_place_del},
            {"n_ban_word", t_weekly_n_ban_word},
            {"n_no_prices", t_weekly_n_no_prices},
            {"n_switch_pub", t_weekly_n_switch_pub},
            {"n_short_lim", t_weekly_n_short_lim},
            {"n_quiet_day", t_weekly_n_quiet_day},
            {"n_svc_pause", t_weekly_n_svc_pause},
            {"n_zero_0", t_weekly_n_zero_0},
            {"n_zero_1", t_weekly_n_zero_1},
            {"n_zero_2", t_weekly_n_zero_2})
