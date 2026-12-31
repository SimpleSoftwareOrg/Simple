#include "ctest/ctest.h"
#include "lib/sim/accountsim/tests/accountsim_kit.h"
#include "lib/sim/accountsim/tests/accountsim_week.h"

enum { ATTEMPTS = 100000, ONE_IN_TEN = 100000, EXPECTED = 10000, TWO_PERCENT = 200, SEED = 1237 };

static accountsim_kit g_kit;
static accountsim_week g_week;
static uint32_t g_words[ACCOUNTSIM_DONE + 1];

static void count_and_try_again(accountsim_kit *kit, const accountsim_news *news) {
    g_words[news->word]++;
    if (news->word < ACCOUNTSIM_FAULTS) (void)accountsim_kit_go_on(kit, (accountsim_place){.at_ms = news->at_ms});
}

static const accountsim_kit_ops week_kit_ops = {.answer = count_and_try_again};

static bool open_with_chances(void) {
    accountsim_setup setup = {.accounts = g_kit.accounts, .account_count = 1, .seed = SEED};
    accountsim_kit_lay(&g_kit, 1);
    g_kit.accounts[0].window_count = 0;
    g_kit.turns[0] = (accountsim_turn){.think_ms = 0};
    g_kit.ops = &week_kit_ops;
    for (uint32_t word = ACCOUNTSIM_LIMIT; word < ACCOUNTSIM_FAULTS; word++) g_kit.script.chances[word] = ONE_IN_TEN;
    if (!accountsim_kit_open(&g_kit, 1, 0)) return false;
    setup.hooks = g_kit.sim.hooks;
    return accountsim_init(&g_kit.sim, &setup);
}

static void t_each_fault_comes_as_often_as_the_script_says(ctest_t *test) {
    static const uint32_t wanted[] = {0, 9931, 9969, 10127, 9916, 10029, 9877, 0, 40151};
    CHECK(test, open_with_chances());
    while (g_kit.told < ATTEMPTS) {
        if (accountsim_state_of(&g_kit.sim, 0) == ACCOUNTSIM_FREE) (void)accountsim_kit_start(&g_kit, 0, 0);
        accountsim_advance(&g_kit.sim, accountsim_next_ms(&g_kit.sim));
    }
    for (uint32_t word = 0; word <= ACCOUNTSIM_DONE; word++) CHECK_EQ_U64(test, g_words[word], wanted[word]);
    for (uint32_t word = ACCOUNTSIM_LIMIT; word < ACCOUNTSIM_FAULTS; word++) {
        CHECK(test, g_words[word] >= EXPECTED - TWO_PERCENT && g_words[word] <= EXPECTED + TWO_PERCENT);
    }
}

static uint64_t digest_of(uint64_t seed, uint64_t step_ms) {
    accountsim_week_lay(&g_week, seed, ACCOUNTSIM_WEEK_ACCOUNTS, ACCOUNTSIM_WEEK_SESSIONS);
    accountsim_week_run(&g_week, step_ms);
    return g_week.digest;
}

static void t_the_same_seed_gives_the_same_week(ctest_t *test) {
    static const uint64_t words[] = {0, 5433, 215, 203, 214, 202, 227, 0, 271};
    CHECK_EQ_U64(test, digest_of(SEED, ACCOUNTSIM_WEEK_END_MS), 10829170716001144659u);
    for (uint32_t word = 0; word <= ACCOUNTSIM_DONE; word++) CHECK_EQ_U64(test, g_week.words[word], words[word]);
    CHECK_EQ_U64(test, digest_of(SEED, ACCOUNTSIM_WEEK_END_MS), 10829170716001144659u);
    CHECK(test, digest_of(SEED + 1, ACCOUNTSIM_WEEK_END_MS) != 10829170716001144659u);
}

static void t_small_steps_give_the_same_week_as_one_large_step(ctest_t *test) {
    CHECK_EQ_U64(test, digest_of(SEED, 7777777), 10829170716001144659u);
    CHECK_EQ_U64(test, accountsim_look(&g_week.sim, 0, 1).used_milli[0], 0);
    CHECK_EQ_U64(test, accountsim_look(&g_week.sim, 1, 1).used_milli[0], 6000886000);
}

CTEST_SUITE("accountsim_week",
            {"each_fault_comes_as_often_as_the_script_says", t_each_fault_comes_as_often_as_the_script_says},
            {"the_same_seed_gives_the_same_week", t_the_same_seed_gives_the_same_week},
            {"small_steps_give_the_same_week_as_one_large_step", t_small_steps_give_the_same_week_as_one_large_step})
