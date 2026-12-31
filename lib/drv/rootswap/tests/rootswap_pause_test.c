#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"

enum { SOME_TURNS = 4, YOUNG_STEP_MS = 250, TEN_MIN_MAX_STEPS = 4000 };

static bool always_half_open(const void *self) {
    (void)self;
    return false;
}

static bool run_fresh_halves_until_end(uint64_t ordered) {
    for (uint32_t step = 0; step < TEN_MIN_MAX_STEPS && swap_kit.ends == 0; step++) {
        if (swap_kit_turns(1) != ROOT_GOING) return false;
        if (swap_kit.ends == 0) simclock_advance(&fx_clock, YOUNG_STEP_MS);
    }
    return swap_kit.ends == 1 && swap_kit.end == ROOTSWAP_REFUSED && rootswap_now(&rootswap_one) - ordered >= ROOTSWAP_GIVE_UP_MS;
}

static void t_fresh_halves_still_end_at_ten_minutes(ctest_t *test) {
    drv *driver;
    uint64_t ordered;
    root_fx_reset();
    CHECK(test, swap_kit_starts() && swap_kit_turns(SOME_TURNS) == ROOT_GOING);
    swap_kit.offered = true;
    driver = &rootswap_one.running.memory->loop.drivers[0];
    driver->calm = always_half_open;
    ordered = rootswap_now(&rootswap_one);
    CHECK(test, run_fresh_halves_until_end(ordered));
    CHECK(test, swap_kit_running() == 0);
}

CTEST_SUITE("rootswap_pause", {"fresh_halves_still_end_at_ten_minutes", t_fresh_halves_still_end_at_ten_minutes})
