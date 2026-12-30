#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static void t_weekly_nle_base(ctest_t *test) {
    posting_walk_weekly_run_base(test, "nle", true);
}

static void t_weekly_nle_show(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 21u, 19u, 'v', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_approve(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 26u, 14u, 'a', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 20u, 20u, 'e', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_reject(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 18u, 22u, 'r', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_withdraw(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 24u, 16u, 'w', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_no_edit(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 19u, 21u, 'C', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_no_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 19u, 21u, 'D', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_begins(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 19u, 21u, 'T', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_over(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 18u, 22u, 'O', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_restart(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 20u, 20u, 'S', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_manual(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 20u, 20u, 'I', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_place_chg(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 20u, 20u, 'V', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_place_del(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 20u, 20u, 'd', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_ban_word(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 19u, 21u, 'q', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_edit_price(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 20u, 20u, 'J', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_no_prices(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 19u, 21u, 'F', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_switch_pub(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 20u, 20u, 's', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_short_lim(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 18u, 22u, '<', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_quiet_day(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 19u, 21u, '~', {0}};
    posting_walk_weekly_run_slice(test, &slice);
}

static void t_weekly_nle_zero_0(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nle", "clfxy");
}

static void t_weekly_nle_zero_1(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nle", "bpYNX");
}

static void t_weekly_nle_zero_2(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nle", "BMKLA");
}

static void t_weekly_nle_zero_3(ctest_t *test) {
    posting_walk_weekly_run_zero_acts(test, "nle", "uGU^-");
}

CTEST_SUITE("posting_walk_weekly_nle",
            {"nle_base", t_weekly_nle_base},
            {"nle_show", t_weekly_nle_show},
            {"nle_approve", t_weekly_nle_approve},
            {"nle_edit", t_weekly_nle_edit},
            {"nle_reject", t_weekly_nle_reject},
            {"nle_withdraw", t_weekly_nle_withdraw},
            {"nle_no_edit", t_weekly_nle_no_edit},
            {"nle_no_del", t_weekly_nle_no_del},
            {"nle_begins", t_weekly_nle_begins},
            {"nle_over", t_weekly_nle_over},
            {"nle_restart", t_weekly_nle_restart},
            {"nle_manual", t_weekly_nle_manual},
            {"nle_place_chg", t_weekly_nle_place_chg},
            {"nle_place_del", t_weekly_nle_place_del},
            {"nle_ban_word", t_weekly_nle_ban_word},
            {"nle_edit_price", t_weekly_nle_edit_price},
            {"nle_no_prices", t_weekly_nle_no_prices},
            {"nle_switch_pub", t_weekly_nle_switch_pub},
            {"nle_short_lim", t_weekly_nle_short_lim},
            {"nle_quiet_day", t_weekly_nle_quiet_day},
            {"nle_zero_0", t_weekly_nle_zero_0},
            {"nle_zero_1", t_weekly_nle_zero_1},
            {"nle_zero_2", t_weekly_nle_zero_2},
            {"nle_zero_3", t_weekly_nle_zero_3})
