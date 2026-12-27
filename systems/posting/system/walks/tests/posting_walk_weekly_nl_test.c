#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_nl_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "nl", true);
}

static void t_weekly_nl_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 18u, 22u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 20u, 20u, 'e', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 24u, 16u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 15u, 25u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 17u, 23u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 17u, 23u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 16u, 24u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 18u, 22u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 16u, 24u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 16u, 24u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 16u, 24u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 18u, 22u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_edit_price(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 20u, 20u, 'J', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 17u, 23u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 18u, 22u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 17u, 23u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 17u, 23u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nl_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nl", "clfxyb");
}

static void t_weekly_nl_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nl", "arpYNX");
}

static void t_weekly_nl_zero_2(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nl", "BMKLAu");
}

static void t_weekly_nl_zero_3(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nl", "GU^-");
}

CTEST_SUITE("posting_walk_weekly_nl",
            {"nl_base", t_weekly_nl_base},
            {"nl_show", t_weekly_nl_show},
            {"nl_edit", t_weekly_nl_edit},
            {"nl_withdraw", t_weekly_nl_withdraw},
            {"nl_no_edit", t_weekly_nl_no_edit},
            {"nl_no_del", t_weekly_nl_no_del},
            {"nl_begins", t_weekly_nl_begins},
            {"nl_over", t_weekly_nl_over},
            {"nl_restart", t_weekly_nl_restart},
            {"nl_manual", t_weekly_nl_manual},
            {"nl_place_chg", t_weekly_nl_place_chg},
            {"nl_place_del", t_weekly_nl_place_del},
            {"nl_ban_word", t_weekly_nl_ban_word},
            {"nl_edit_price", t_weekly_nl_edit_price},
            {"nl_no_prices", t_weekly_nl_no_prices},
            {"nl_switch_pub", t_weekly_nl_switch_pub},
            {"nl_short_lim", t_weekly_nl_short_lim},
            {"nl_quiet_day", t_weekly_nl_quiet_day},
            {"nl_zero_0", t_weekly_nl_zero_0},
            {"nl_zero_1", t_weekly_nl_zero_1},
            {"nl_zero_2", t_weekly_nl_zero_2},
            {"nl_zero_3", t_weekly_nl_zero_3})
