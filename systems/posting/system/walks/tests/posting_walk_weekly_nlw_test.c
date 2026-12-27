#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_nlw_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "nlw", true);
}

static void t_weekly_nlw_call(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 24u, 16u, 'c', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_ok(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 17u, 23u, 'l', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_refused(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 18u, 22u, 'f', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_lost(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 15u, 25u, 'x', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_lost_done(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 15u, 25u, 'y', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 24u, 16u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 26u, 14u, 'e', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 24u, 16u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 23u, 17u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 17u, 23u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 23u, 17u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 22u, 18u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 24u, 16u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 18u, 22u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 18u, 22u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 18u, 22u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 24u, 16u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_edit_price(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 26u, 14u, 'J', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 23u, 17u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 18u, 22u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 23u, 17u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 23u, 17u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_svc_pause(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlw", 24u, 16u, '^', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlw_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlw", "barpYN");
}

static void t_weekly_nlw_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlw", "XBMKLA");
}

static void t_weekly_nlw_zero_2(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlw", "uGU-");
}

CTEST_SUITE("posting_walk_weekly_nlw",
            {"nlw_base", t_weekly_nlw_base},
            {"nlw_call", t_weekly_nlw_call},
            {"nlw_ok", t_weekly_nlw_ok},
            {"nlw_refused", t_weekly_nlw_refused},
            {"nlw_lost", t_weekly_nlw_lost},
            {"nlw_lost_done", t_weekly_nlw_lost_done},
            {"nlw_show", t_weekly_nlw_show},
            {"nlw_edit", t_weekly_nlw_edit},
            {"nlw_withdraw", t_weekly_nlw_withdraw},
            {"nlw_no_edit", t_weekly_nlw_no_edit},
            {"nlw_no_del", t_weekly_nlw_no_del},
            {"nlw_begins", t_weekly_nlw_begins},
            {"nlw_over", t_weekly_nlw_over},
            {"nlw_restart", t_weekly_nlw_restart},
            {"nlw_manual", t_weekly_nlw_manual},
            {"nlw_place_chg", t_weekly_nlw_place_chg},
            {"nlw_place_del", t_weekly_nlw_place_del},
            {"nlw_ban_word", t_weekly_nlw_ban_word},
            {"nlw_edit_price", t_weekly_nlw_edit_price},
            {"nlw_no_prices", t_weekly_nlw_no_prices},
            {"nlw_switch_pub", t_weekly_nlw_switch_pub},
            {"nlw_short_lim", t_weekly_nlw_short_lim},
            {"nlw_quiet_day", t_weekly_nlw_quiet_day},
            {"nlw_svc_pause", t_weekly_nlw_svc_pause},
            {"nlw_zero_0", t_weekly_nlw_zero_0},
            {"nlw_zero_1", t_weekly_nlw_zero_1},
            {"nlw_zero_2", t_weekly_nlw_zero_2})
