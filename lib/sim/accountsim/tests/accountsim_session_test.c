#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/sim/accountsim/tests/accountsim_kit.h"

enum { TURNS = 3, ROOMY = 1000000, AGAIN = 4000 };

static accountsim_kit g_kit;

static void begin(void) {
    accountsim_kit_lay(&g_kit, TURNS);
    for (uint32_t account = 0; account < 2; account++) g_kit.accounts[account].windows[0].limit[0] = ROOMY;
    for (uint32_t turn = 0; turn < TURNS; turn++) g_kit.turns[turn].again = AGAIN;
    (void)accountsim_kit_open(&g_kit, 2, 0);
    (void)accountsim_kit_start(&g_kit, 0, 0);
}

static uint64_t used_milli(uint32_t account) {
    return accountsim_look(&g_kit.sim, account, 0).used_milli[0];
}

static void goes_on(ctest_t *test, uint64_t stop_ms, accountsim_place place, uint64_t done_ms) {
    begin();
    accountsim_advance(&g_kit.sim, stop_ms);
    CHECK(test, accountsim_stop(&g_kit.sim, 0));
    CHECK_EQ_U64(test, accountsim_kit_go_on(&g_kit, place), ACCOUNTSIM_OK);
    accountsim_advance(&g_kit.sim, 1000000);
    CHECK_EQ_U64(test, g_kit.told, 1);
    CHECK_EQ_U64(test, g_kit.news[0].word, ACCOUNTSIM_DONE);
    CHECK_EQ_U64(test, g_kit.news[0].at_ms, done_ms);
    CHECK_EQ_U64(test, g_kit.news[0].account, place.account);
    CHECK_EQ_U64(test, g_kit.news[0].machine, place.machine);
}

static void t_a_session_goes_on_elsewhere_and_reads_again_what_the_script_says(ctest_t *test) {
    goes_on(test, 100000, (accountsim_place){.at_ms = 200000, .account = 1, .turn = 1}, 380000);
    CHECK_EQ_U64(test, used_milli(0), 600000);
    CHECK_EQ_U64(test, used_milli(1), 4600000);
    goes_on(test, 100000, (accountsim_place){.at_ms = 200000, .machine = 7, .turn = 1}, 380000);
    CHECK_EQ_U64(test, used_milli(0), 5200000);
}

static void t_on_the_same_place_nothing_is_read_again(ctest_t *test) {
    goes_on(test, 100000, (accountsim_place){.at_ms = 200000, .turn = 1}, 380000);
    CHECK_EQ_U64(test, used_milli(0), 1200000);
}

static void t_a_session_can_go_back_to_an_earlier_turn(ctest_t *test) {
    goes_on(test, 200000, (accountsim_place){.at_ms = 300000, .account = 1}, 570000);
    CHECK_EQ_U64(test, used_milli(0), 900000);
    CHECK_EQ_U64(test, used_milli(1), 4900000);
}

static void t_only_a_session_that_stands_goes_on(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, accountsim_kit_go_on(&g_kit, (accountsim_place){0}), ACCOUNTSIM_E_SESSION);
    accountsim_advance(&g_kit.sim, 100000);
    CHECK_EQ_U64(test, accountsim_state_of(&g_kit.sim, 0), ACCOUNTSIM_THINKS);
    CHECK(test, accountsim_stop(&g_kit.sim, 0));
    CHECK(test, !accountsim_stop(&g_kit.sim, 0));
    CHECK_EQ_U64(test, accountsim_next_ms(&g_kit.sim), ACCOUNTSIM_NEVER);
    CHECK_EQ_U64(test, accountsim_kit_go_on(&g_kit, (accountsim_place){.turn = 2}), ACCOUNTSIM_E_PLACE);
    CHECK_EQ_U64(test, accountsim_kit_go_on(&g_kit, (accountsim_place){.account = 2}), ACCOUNTSIM_E_PLACE);
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 0, 0), ACCOUNTSIM_E_SESSION);
    CHECK_EQ_U64(test, accountsim_kit_go_on(&g_kit, (accountsim_place){.turn = 1}), ACCOUNTSIM_OK);
    CHECK_EQ_U64(test, accountsim_next_ms(&g_kit.sim), 100001);
    CHECK(test, !accountsim_stop(&g_kit.sim, 1));
    CHECK(test, !accountsim_stop(&g_kit.sim, ACCOUNTSIM_SESSIONS));
}

static void after_ten_seconds(accountsim_kit *kit, const accountsim_news *news) {
    if (news->word < ACCOUNTSIM_FAULTS) (void)accountsim_kit_go_on(kit, (accountsim_place){.at_ms = news->at_ms + 10000, .turn = news->turn});
}

static const accountsim_kit_ops session_kit_ops = {.answer = after_ten_seconds};

static void t_each_fault_at_its_set_turn_comes_once(ctest_t *test) {
    static const uint64_t at_ms[] = {0, 11000, 22000, 38000, 49000, 61000, 72000};
    accountsim_kit_lay(&g_kit, 6);
    g_kit.accounts[0].windows[0].limit[0] = ROOMY;
    g_kit.script.silent_ms = 5000;
    g_kit.script.limit_ms = 70000;
    g_kit.ops = &session_kit_ops;
    for (uint32_t turn = 0; turn < 6; turn++) {
        g_kit.turns[turn].fault = turn + 1;
        g_kit.turns[turn].think_ms = 1000;
        g_kit.turns[turn].command_ms = 0;
    }
    CHECK(test, accountsim_kit_open(&g_kit, 1, 0));
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 0, 0), ACCOUNTSIM_OK);
    accountsim_advance(&g_kit.sim, 1000000);
    CHECK_EQ_U64(test, g_kit.told, 7);
    for (uint32_t index = 0; index < 7; index++) {
        CHECK_EQ_U64(test, g_kit.news[index].word, index < 6 ? index + 1 : ACCOUNTSIM_DONE);
        CHECK_EQ_U64(test, g_kit.news[index].at_ms, at_ms[index]);
        CHECK_EQ_U64(test, g_kit.news[index].back_ms, index == 0 ? 70000 : ACCOUNTSIM_NEVER);
    }
    CHECK_EQ_U64(test, used_milli(0), 2300000);
}

static void t_a_limit_in_the_script_can_come_without_a_time(ctest_t *test) {
    begin();
    g_kit.turns[0].fault = ACCOUNTSIM_LIMIT;
    accountsim_advance(&g_kit.sim, 1000000);
    CHECK_EQ_U64(test, g_kit.told, 1);
    CHECK_EQ_U64(test, g_kit.news[0].back_ms, ACCOUNTSIM_NEVER);
    CHECK_EQ_U64(test, used_milli(0), 0);
}

static accountsim_rc start_with(uint32_t turns, uint32_t model, uint32_t first_chance, uint32_t second_chance) {
    begin();
    g_kit.script.turn_count = turns;
    g_kit.script.model = model;
    g_kit.script.chances[ACCOUNTSIM_LIMIT] = first_chance;
    g_kit.script.chances[ACCOUNTSIM_NO_RESULT] = second_chance;
    return accountsim_kit_start(&g_kit, 1, 0);
}

static void t_a_wrong_script_is_refused(ctest_t *test) {
    static const boxsim_script box = {.step_count = 0};
    CHECK_EQ_U64(test, start_with(64, 3, 1, 999999), ACCOUNTSIM_OK);
    CHECK_EQ_U64(test, start_with(0, 0, 0, 0), ACCOUNTSIM_E_SCRIPT);
    CHECK_EQ_U64(test, start_with(65, 0, 0, 0), ACCOUNTSIM_E_SCRIPT);
    CHECK_EQ_U64(test, start_with(1, 4, 0, 0), ACCOUNTSIM_E_SCRIPT);
    CHECK_EQ_U64(test, start_with(1, 0, 2, 999999), ACCOUNTSIM_E_SCRIPT);
    begin();
    g_kit.script.chances[ACCOUNTSIM_NOTHING] = 1;
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 1, 0), ACCOUNTSIM_E_SCRIPT);
    begin();
    g_kit.turns[2].fault = ACCOUNTSIM_WANTS_A_BOX;
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 1, 0), ACCOUNTSIM_E_SCRIPT);
    begin();
    g_kit.turns[2].box = &box;
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 1, 0), ACCOUNTSIM_E_SCRIPT);
    g_kit.turns[2].command_ms = 0;
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 1, 0), ACCOUNTSIM_OK);
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 2, 2), ACCOUNTSIM_E_PLACE);
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 255, 1), ACCOUNTSIM_OK);
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 256, 1), ACCOUNTSIM_E_SESSION);
}

static bool opens_with(accountsim_window window) {
    accountsim_kit_lay(&g_kit, 1);
    g_kit.accounts[1].windows[0] = window;
    return accountsim_kit_open(&g_kit, 2, 0);
}

static void t_a_wrong_account_is_refused(ctest_t *test) {
    const accountsim_window good = {.length_ms = ACCOUNTSIM_LENGTH_MOST_MS, .phase_ms = ACCOUNTSIM_LENGTH_MOST_MS - 1,
                                    .limit = {ACCOUNTSIM_LIMIT_MOST}, .weight_milli = {ACCOUNTSIM_WEIGHT_MOST}};
    accountsim_window window = good;
    CHECK(test, opens_with(good));
    window.phase_ms = window.length_ms;
    CHECK(test, !opens_with(window));
    CHECK(test, !opens_with((accountsim_window){0}));
    window = good;
    window.length_ms++;
    CHECK(test, !opens_with(window));
    window = good;
    window.limit[3] = ACCOUNTSIM_LIMIT_MOST + 1;
    CHECK(test, !opens_with(window));
    window = good;
    window.weight_milli[2] = ACCOUNTSIM_WEIGHT_MOST + 1;
    CHECK(test, !opens_with(window));
    accountsim_kit_lay(&g_kit, 1);
    CHECK(test, accountsim_kit_open(&g_kit, 16, 0));
    CHECK(test, !accountsim_kit_open(&g_kit, 17, 0));
    g_kit.accounts[0].window_count = 5;
    CHECK(test, !accountsim_kit_open(&g_kit, 1, 0));
}

CTEST_SUITE("accountsim_session",
            {"a_session_goes_on_elsewhere_and_reads_again_what_the_script_says",
             t_a_session_goes_on_elsewhere_and_reads_again_what_the_script_says},
            {"on_the_same_place_nothing_is_read_again", t_on_the_same_place_nothing_is_read_again},
            {"a_session_can_go_back_to_an_earlier_turn", t_a_session_can_go_back_to_an_earlier_turn},
            {"only_a_session_that_stands_goes_on", t_only_a_session_that_stands_goes_on},
            {"each_fault_at_its_set_turn_comes_once", t_each_fault_at_its_set_turn_comes_once},
            {"a_limit_in_the_script_can_come_without_a_time", t_a_limit_in_the_script_can_come_without_a_time},
            {"a_wrong_script_is_refused", t_a_wrong_script_is_refused},
            {"a_wrong_account_is_refused", t_a_wrong_account_is_refused})
