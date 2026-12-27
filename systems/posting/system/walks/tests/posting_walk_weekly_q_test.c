#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_q_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "Q", true);
}

static void t_weekly_q_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 21u, 19u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 20u, 20u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_sched_now(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 27u, 13u, 'p', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 20u, 20u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 20u, 20u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 23u, 17u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 18u, 22u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 21u, 19u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_nb_ok(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 19u, 21u, 'N', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_nb_wd(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 19u, 21u, 'X', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_week_out(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 26u, 14u, 'B', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 21u, 19u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_sched_anew(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 21u, 19u, 'L', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 19u, 21u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 19u, 21u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 21u, 19u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 20u, 20u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 21u, 19u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 20u, 20u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 19u, 21u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_q_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "Q", "clfxyba");
}

static void t_weekly_q_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "Q", "erYMKAu");
}

static void t_weekly_q_zero_2(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "Q", "GUJ^-");
}

CTEST_SUITE("posting_walk_weekly_q",
            {"q_base", t_weekly_q_base},
            {"q_show", t_weekly_q_show},
            {"q_withdraw", t_weekly_q_withdraw},
            {"q_sched_now", t_weekly_q_sched_now},
            {"q_no_edit", t_weekly_q_no_edit},
            {"q_no_del", t_weekly_q_no_del},
            {"q_begins", t_weekly_q_begins},
            {"q_over", t_weekly_q_over},
            {"q_restart", t_weekly_q_restart},
            {"q_nb_ok", t_weekly_q_nb_ok},
            {"q_nb_wd", t_weekly_q_nb_wd},
            {"q_week_out", t_weekly_q_week_out},
            {"q_manual", t_weekly_q_manual},
            {"q_sched_anew", t_weekly_q_sched_anew},
            {"q_place_chg", t_weekly_q_place_chg},
            {"q_place_del", t_weekly_q_place_del},
            {"q_ban_word", t_weekly_q_ban_word},
            {"q_no_prices", t_weekly_q_no_prices},
            {"q_switch_pub", t_weekly_q_switch_pub},
            {"q_short_lim", t_weekly_q_short_lim},
            {"q_quiet_day", t_weekly_q_quiet_day},
            {"q_zero_0", t_weekly_q_zero_0},
            {"q_zero_1", t_weekly_q_zero_1},
            {"q_zero_2", t_weekly_q_zero_2})
