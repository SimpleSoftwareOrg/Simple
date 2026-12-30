#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_nlea_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "nlea", true);
}

static void t_weekly_nlea_call(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 26u, 14u, 'c', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_ok(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 18u, 22u, 'l', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_refused(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 18u, 22u, 'f', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_lost(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 17u, 23u, 'x', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_lost_done(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 17u, 23u, 'y', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 26u, 14u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 20u, 20u, 'e', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 16u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_sched_now(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 16u, 'p', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 17u, 23u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 25u, 15u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 25u, 15u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 16u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 26u, 14u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 16u, 24u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_sched_anew(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 16u, 'L', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 16u, 24u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 16u, 24u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 20u, 20u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_edit_price(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 20u, 20u, 'J', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 25u, 15u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 20u, 20u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 19u, 21u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 16u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_svc_pause(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 26u, 14u, '^', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_no_edit_switch(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nleaC", 17u, 23u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nlea_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlea", "barYNXB");
}

static void t_weekly_nlea_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nlea", "MKAuGU-");
}

CTEST_SUITE("posting_walk_weekly_nlea",
            {"nlea_base", t_weekly_nlea_base},
            {"nlea_call", t_weekly_nlea_call},
            {"nlea_ok", t_weekly_nlea_ok},
            {"nlea_refused", t_weekly_nlea_refused},
            {"nlea_lost", t_weekly_nlea_lost},
            {"nlea_lost_done", t_weekly_nlea_lost_done},
            {"nlea_show", t_weekly_nlea_show},
            {"nlea_edit", t_weekly_nlea_edit},
            {"nlea_withdraw", t_weekly_nlea_withdraw},
            {"nlea_sched_now", t_weekly_nlea_sched_now},
            {"nlea_no_edit", t_weekly_nlea_no_edit},
            {"nlea_no_edit_switch", t_weekly_nlea_no_edit_switch},
            {"nlea_no_del", t_weekly_nlea_no_del},
            {"nlea_begins", t_weekly_nlea_begins},
            {"nlea_over", t_weekly_nlea_over},
            {"nlea_restart", t_weekly_nlea_restart},
            {"nlea_manual", t_weekly_nlea_manual},
            {"nlea_sched_anew", t_weekly_nlea_sched_anew},
            {"nlea_place_chg", t_weekly_nlea_place_chg},
            {"nlea_place_del", t_weekly_nlea_place_del},
            {"nlea_ban_word", t_weekly_nlea_ban_word},
            {"nlea_edit_price", t_weekly_nlea_edit_price},
            {"nlea_no_prices", t_weekly_nlea_no_prices},
            {"nlea_switch_pub", t_weekly_nlea_switch_pub},
            {"nlea_short_lim", t_weekly_nlea_short_lim},
            {"nlea_quiet_day", t_weekly_nlea_quiet_day},
            {"nlea_svc_pause", t_weekly_nlea_svc_pause},
            {"nlea_zero_0", t_weekly_nlea_zero_0},
            {"nlea_zero_1", t_weekly_nlea_zero_1})
