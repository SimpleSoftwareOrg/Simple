#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_qpl_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "Qpl", true);
}

static void t_weekly_qpl_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 21u, 19u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 23u, 17u, 'e', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 27u, 13u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 18u, 22u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 20u, 20u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 19u, 21u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 18u, 22u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 21u, 19u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_nb_ok(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 19u, 21u, 'N', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_nb_wd(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 19u, 21u, 'X', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_week_out(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 20u, 20u, 'B', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 19u, 21u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 19u, 21u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 19u, 21u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 21u, 19u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_edit_price(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 23u, 17u, 'J', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 20u, 20u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 21u, 19u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 20u, 20u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qpl", 20u, 20u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_qpl_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "Qpl", "clfxyba");
}

static void t_weekly_qpl_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "Qpl", "rpYMKLA");
}

static void t_weekly_qpl_zero_2(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "Qpl", "uGU^-");
}

CTEST_SUITE("posting_walk_weekly_qpl",
            {"qpl_base", t_weekly_qpl_base},
            {"qpl_show", t_weekly_qpl_show},
            {"qpl_edit", t_weekly_qpl_edit},
            {"qpl_withdraw", t_weekly_qpl_withdraw},
            {"qpl_no_edit", t_weekly_qpl_no_edit},
            {"qpl_no_del", t_weekly_qpl_no_del},
            {"qpl_begins", t_weekly_qpl_begins},
            {"qpl_over", t_weekly_qpl_over},
            {"qpl_restart", t_weekly_qpl_restart},
            {"qpl_nb_ok", t_weekly_qpl_nb_ok},
            {"qpl_nb_wd", t_weekly_qpl_nb_wd},
            {"qpl_week_out", t_weekly_qpl_week_out},
            {"qpl_manual", t_weekly_qpl_manual},
            {"qpl_place_chg", t_weekly_qpl_place_chg},
            {"qpl_place_del", t_weekly_qpl_place_del},
            {"qpl_ban_word", t_weekly_qpl_ban_word},
            {"qpl_edit_price", t_weekly_qpl_edit_price},
            {"qpl_no_prices", t_weekly_qpl_no_prices},
            {"qpl_switch_pub", t_weekly_qpl_switch_pub},
            {"qpl_short_lim", t_weekly_qpl_short_lim},
            {"qpl_quiet_day", t_weekly_qpl_quiet_day},
            {"qpl_zero_0", t_weekly_qpl_zero_0},
            {"qpl_zero_1", t_weekly_qpl_zero_1},
            {"qpl_zero_2", t_weekly_qpl_zero_2})
