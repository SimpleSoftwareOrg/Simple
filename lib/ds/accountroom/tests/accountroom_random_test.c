#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/accountroom/accountroom.h"
#include "lib/ds/accountroom/tests/accountroom_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { RANDOM_CASES = 2000, RANDOM_SEED = 1326, RANDOM_HOUR_MOST = 400000, RANDOM_RESET_MOST = 299, RANDOM_RUN_MOST = 2000 };

static accountroom_account g_single;
static accountroom_account g_changed;

static uint32_t make_random_account(simrng_t *random) {
    uint32_t window_count = (uint32_t)simrng_below(random, ACCOUNTROOM_WINDOWS) + 1;
    accountroom_kit_empty();
    for (uint32_t place = 0; place < window_count; place++) {
        uint32_t left_ppm = (uint32_t)simrng_below(random, ACCOUNTROOM_WHOLE_PPM + 1);
        uint64_t hour_ppm = simrng_below(random, RANDOM_HOUR_MOST) + 1;
        uint32_t reset_minutes = (uint32_t)simrng_below(random, RANDOM_RESET_MOST) + 1;
        uint32_t length_minutes = (uint32_t)simrng_below(random, 144000 - ACCOUNTROOM_KIT_FIVE) + ACCOUNTROOM_KIT_FIVE;
        (void)accountroom_kit_add(left_ppm, hour_ppm, reset_minutes, length_minutes);
    }
    return (uint32_t)simrng_below(random, RANDOM_RUN_MOST) + 1;
}

static void check_never_more(ctest_t *test, accountroom_answer before, accountroom_answer after) {
    CHECK(test, after.side_by_side <= before.side_by_side);
    for (uint32_t place = 0; place < ACCOUNTROOM_WINDOWS; place++) {
        CHECK(test, after.agent_ms[place] <= before.agent_ms[place]);
    }
}

static void t_a_larger_used_share_never_gives_more(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, RANDOM_SEED);
    for (uint32_t step = 0; step < RANDOM_CASES; step++) {
        uint32_t run_minutes = make_random_account(&random);
        accountroom_question question = accountroom_kit_run(run_minutes);
        uint32_t target = (uint32_t)simrng_below(&random, accountroom_kit_account()->window_count);
        accountroom_answer before = accountroom_of(accountroom_kit_account(), &question);
        uint32_t old_left = accountroom_kit_account()->window[target].left_ppm;
        uint32_t new_left = (uint32_t)simrng_below(&random, old_left + 1);
        accountroom_answer after;
        g_changed = *accountroom_kit_account();
        g_changed.window[target].left_ppm = new_left;
        after = accountroom_of(&g_changed, &question);
        check_never_more(test, before, after);
    }
}

static void t_a_dearer_hour_never_gives_more(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, RANDOM_SEED);
    for (uint32_t step = 0; step < RANDOM_CASES; step++) {
        uint32_t run_minutes = make_random_account(&random);
        accountroom_question question = accountroom_kit_run(run_minutes);
        uint32_t target = (uint32_t)simrng_below(&random, accountroom_kit_account()->window_count);
        accountroom_answer before = accountroom_of(accountroom_kit_account(), &question);
        uint64_t rise = simrng_below(&random, RANDOM_HOUR_MOST + 1);
        accountroom_answer after;
        g_changed = *accountroom_kit_account();
        g_changed.window[target].hour_ppm[0] += rise;
        after = accountroom_of(&g_changed, &question);
        check_never_more(test, before, after);
    }
}

static void t_the_answer_is_the_fewest_of_its_windows(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, RANDOM_SEED);
    for (uint32_t step = 0; step < RANDOM_CASES; step++) {
        uint32_t run_minutes = make_random_account(&random);
        accountroom_question question = accountroom_kit_run(run_minutes);
        accountroom_account *account = accountroom_kit_account();
        accountroom_answer whole = accountroom_of(account, &question);
        uint64_t fewest = UINT64_MAX;
        uint64_t chosen = UINT64_MAX;
        for (uint32_t place = 0; place < account->window_count; place++) {
            accountroom_answer one;
            g_single.window_count = 1;
            g_single.window[0] = account->window[place];
            one = accountroom_of(&g_single, &question);
            if (one.side_by_side < fewest) fewest = one.side_by_side;
            if (place == whole.narrowest) chosen = one.side_by_side;
        }
        CHECK_EQ_U64(test, whole.side_by_side, fewest);
        CHECK_EQ_U64(test, chosen, fewest);
    }
}

CTEST_SUITE("accountroom_random",
            {"a_larger_used_share_never_gives_more", t_a_larger_used_share_never_gives_more},
            {"a_dearer_hour_never_gives_more", t_a_dearer_hour_never_gives_more},
            {"the_answer_is_the_fewest_of_its_windows", t_the_answer_is_the_fewest_of_its_windows})
