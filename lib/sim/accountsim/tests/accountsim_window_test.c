#include "ctest/ctest.h"
#include "lib/sim/accountsim/tests/accountsim_kit.h"

enum { TURNS = 10, FIVE_HOURS = ACCOUNTSIM_KIT_FIVE_HOURS_MS, WEEK = ACCOUNTSIM_KIT_WEEK_MS };

static accountsim_kit g_kit;

static void news_is(ctest_t *test, uint32_t index, accountsim_news wanted) {
    const accountsim_news *news = &g_kit.news[index];
    CHECK(test, index < g_kit.told);
    CHECK_EQ_U64(test, news->word, wanted.word);
    CHECK_EQ_U64(test, news->session, wanted.session);
    CHECK_EQ_U64(test, news->turn, wanted.turn);
    CHECK_EQ_U64(test, news->at_ms, wanted.at_ms);
    CHECK_EQ_U64(test, news->back_ms, wanted.back_ms);
}

static void level_is(ctest_t *test, uint32_t window, uint64_t used_milli, uint64_t until_ms) {
    accountsim_level level = accountsim_look(&g_kit.sim, 0, window);
    CHECK_EQ_U64(test, level.used_milli[0], used_milli);
    CHECK_EQ_U64(test, level.until_ms, until_ms);
}

static void one_window(uint64_t limit, accountsim_begin begin, uint64_t now_ms) {
    accountsim_kit_lay(&g_kit, TURNS);
    g_kit.accounts[0].windows[0] = accountsim_kit_window(limit, begin);
    (void)accountsim_kit_open(&g_kit, 1, now_ms);
    (void)accountsim_kit_start(&g_kit, 0, 0);
}

static void t_a_window_empties_at_the_expected_turn(ctest_t *test) {
    one_window(1000, ACCOUNTSIM_FIXED, 1000000);
    accountsim_advance(&g_kit.sim, 2000000);
    CHECK_EQ_U64(test, g_kit.told, 1);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 4, .at_ms = 1360000, .back_ms = 18000000});
    level_is(test, 0, 1200000, 18000000);
    one_window(1000, ACCOUNTSIM_FIRST_USE, 1000000);
    accountsim_advance(&g_kit.sim, 2000000);
    CHECK_EQ_U64(test, g_kit.told, 1);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 4, .at_ms = 1360000, .back_ms = 19000000});
}

static void full_again(ctest_t *test, accountsim_begin begin, uint64_t back_ms) {
    one_window(1000, begin, 1000000);
    accountsim_advance(&g_kit.sim, 2000000);
    CHECK_EQ_U64(test, accountsim_kit_go_on(&g_kit, (accountsim_place){.at_ms = back_ms - 1, .turn = 4}), ACCOUNTSIM_OK);
    accountsim_advance(&g_kit.sim, back_ms - 1);
    CHECK_EQ_U64(test, g_kit.told, 2);
    news_is(test, 1, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 4, .at_ms = back_ms - 1, .back_ms = back_ms});
    CHECK_EQ_U64(test, accountsim_kit_go_on(&g_kit, (accountsim_place){.at_ms = back_ms, .turn = 4}), ACCOUNTSIM_OK);
    accountsim_advance(&g_kit.sim, back_ms);
    CHECK_EQ_U64(test, g_kit.told, 2);
    level_is(test, 0, 300000, back_ms + FIVE_HOURS);
}

static void t_it_is_full_again_at_its_reset(ctest_t *test) {
    full_again(test, ACCOUNTSIM_FIXED, 18000000);
    full_again(test, ACCOUNTSIM_FIRST_USE, 19000000);
}

static void t_a_fixed_window_keeps_its_phase(ctest_t *test) {
    accountsim_kit_lay(&g_kit, 1);
    g_kit.accounts[0].windows[0].begin = ACCOUNTSIM_FIXED;
    g_kit.accounts[0].windows[0].phase_ms = 600000;
    CHECK(test, accountsim_kit_open(&g_kit, 1, 599999));
    level_is(test, 0, 0, 600000);
    CHECK(test, accountsim_kit_open(&g_kit, 1, 600000));
    level_is(test, 0, 0, 18600000);
    CHECK(test, accountsim_kit_open(&g_kit, 1, 0));
    level_is(test, 0, 0, 600000);
    g_kit.accounts[0].windows[0].begin = ACCOUNTSIM_FIRST_USE;
    level_is(test, 0, 0, ACCOUNTSIM_NEVER);
}

static void t_two_sessions_share_one_window(ctest_t *test) {
    accountsim_kit_lay(&g_kit, TURNS);
    CHECK(test, accountsim_kit_open(&g_kit, 2, 0));
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 0, 0), ACCOUNTSIM_OK);
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 1, 0), ACCOUNTSIM_OK);
    accountsim_advance(&g_kit.sim, 1000000);
    CHECK_EQ_U64(test, g_kit.told, 2);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 2, .at_ms = 180000, .back_ms = FIVE_HOURS});
    news_is(test, 1, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .session = 1, .turn = 2, .at_ms = 180000, .back_ms = FIVE_HOURS});
}

static void t_two_accounts_share_nothing(ctest_t *test) {
    accountsim_kit_lay(&g_kit, TURNS);
    CHECK(test, accountsim_kit_open(&g_kit, 2, 0));
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 0, 0), ACCOUNTSIM_OK);
    CHECK_EQ_U64(test, accountsim_kit_start(&g_kit, 1, 1), ACCOUNTSIM_OK);
    accountsim_advance(&g_kit.sim, 1000000);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 4, .at_ms = 360000, .back_ms = FIVE_HOURS});
    news_is(test, 1, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .session = 1, .turn = 4, .at_ms = 360000, .back_ms = FIVE_HOURS});
}

static void t_a_limit_is_reached_at_exactly_its_number(ctest_t *test) {
    one_window(900, ACCOUNTSIM_FIRST_USE, 0);
    accountsim_advance(&g_kit.sim, 1000000);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 3, .at_ms = 270000, .back_ms = FIVE_HOURS});
    one_window(901, ACCOUNTSIM_FIRST_USE, 0);
    accountsim_advance(&g_kit.sim, 1000000);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 4, .at_ms = 360000, .back_ms = FIVE_HOURS});
}

static void two_windows(uint64_t week_limit) {
    accountsim_kit_lay(&g_kit, TURNS);
    g_kit.accounts[0].window_count = 2;
    g_kit.accounts[0].windows[1] = accountsim_kit_window(week_limit, ACCOUNTSIM_FIXED);
    g_kit.accounts[0].windows[1].length_ms = WEEK;
    (void)accountsim_kit_open(&g_kit, 1, 0);
    (void)accountsim_kit_start(&g_kit, 0, 0);
}

static void t_all_full_windows_must_be_over(ctest_t *test) {
    two_windows(900);
    accountsim_advance(&g_kit.sim, 1000000);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 3, .at_ms = 270000, .back_ms = WEEK});
    level_is(test, 0, 900000, FIVE_HOURS);
    level_is(test, 1, 900000, WEEK);
    two_windows(1200);
    accountsim_advance(&g_kit.sim, 1000000);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 4, .at_ms = 360000, .back_ms = WEEK});
    two_windows(1201);
    accountsim_advance(&g_kit.sim, 1000000);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 4, .at_ms = 360000, .back_ms = FIVE_HOURS});
}

static void t_an_account_can_hide_when_it_is_back(ctest_t *test) {
    one_window(1000, ACCOUNTSIM_FIRST_USE, 0);
    g_kit.accounts[0].hides_reset = true;
    accountsim_advance(&g_kit.sim, 1000000);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_LIMIT, .turn = 4, .at_ms = 360000, .back_ms = ACCOUNTSIM_NEVER});
}

static void t_each_model_has_its_own_limit(ctest_t *test) {
    one_window(1000, ACCOUNTSIM_FIRST_USE, 0);
    g_kit.script.model = 1;
    accountsim_advance(&g_kit.sim, 2000000);
    CHECK_EQ_U64(test, g_kit.told, 1);
    news_is(test, 0, (accountsim_news){.word = ACCOUNTSIM_DONE, .turn = 9, .at_ms = 900000, .back_ms = ACCOUNTSIM_NEVER});
    CHECK_EQ_U64(test, accountsim_look(&g_kit.sim, 0, 0).used_milli[1], 3000000);
    level_is(test, 0, 0, FIVE_HOURS);
}

CTEST_SUITE("accountsim_window",
            {"a_window_empties_at_the_expected_turn", t_a_window_empties_at_the_expected_turn},
            {"it_is_full_again_at_its_reset", t_it_is_full_again_at_its_reset},
            {"a_fixed_window_keeps_its_phase", t_a_fixed_window_keeps_its_phase},
            {"two_sessions_share_one_window", t_two_sessions_share_one_window},
            {"two_accounts_share_nothing", t_two_accounts_share_nothing},
            {"a_limit_is_reached_at_exactly_its_number", t_a_limit_is_reached_at_exactly_its_number},
            {"all_full_windows_must_be_over", t_all_full_windows_must_be_over},
            {"an_account_can_hide_when_it_is_back", t_an_account_can_hide_when_it_is_back},
            {"each_model_has_its_own_limit", t_each_model_has_its_own_limit})
