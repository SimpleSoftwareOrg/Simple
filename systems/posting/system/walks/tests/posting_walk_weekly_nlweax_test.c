#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_nlweax_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "nlweax", true);
}

static void t_weekly_nlweax_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 16u, 24u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 15u, 25u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 15u, 25u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 15u, 25u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 15u, 25u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 14u, 26u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 16u, 24u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 16u, 24u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 16u, 24u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 16u, 24u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 16u, 24u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 15u, 25u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 16u, 24u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 15u, 25u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlweax", 15u, 25u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlweax_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlweax", "clfxyb");
}

static void t_weekly_nlweax_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlweax", "aerpYN");
}

static void t_weekly_nlweax_zero_2(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlweax", "XBMKLA");
}

static void t_weekly_nlweax_zero_3(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlweax", "uGUJ^-");
}

CTEST_SUITE("posting_walk_weekly_nlweax",
            {"nlweax_base", t_weekly_nlweax_base},
            {"nlweax_show", t_weekly_nlweax_show},
            {"nlweax_withdraw", t_weekly_nlweax_withdraw},
            {"nlweax_no_edit", t_weekly_nlweax_no_edit},
            {"nlweax_no_del", t_weekly_nlweax_no_del},
            {"nlweax_begins", t_weekly_nlweax_begins},
            {"nlweax_over", t_weekly_nlweax_over},
            {"nlweax_restart", t_weekly_nlweax_restart},
            {"nlweax_manual", t_weekly_nlweax_manual},
            {"nlweax_place_chg", t_weekly_nlweax_place_chg},
            {"nlweax_place_del", t_weekly_nlweax_place_del},
            {"nlweax_ban_word", t_weekly_nlweax_ban_word},
            {"nlweax_no_prices", t_weekly_nlweax_no_prices},
            {"nlweax_switch_pub", t_weekly_nlweax_switch_pub},
            {"nlweax_short_lim", t_weekly_nlweax_short_lim},
            {"nlweax_quiet_day", t_weekly_nlweax_quiet_day},
            {"nlweax_zero_0", t_weekly_nlweax_zero_0},
            {"nlweax_zero_1", t_weekly_nlweax_zero_1},
            {"nlweax_zero_2", t_weekly_nlweax_zero_2},
            {"nlweax_zero_3", t_weekly_nlweax_zero_3})
