#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"
#include "lib/io/posix_own/tests/stack_kit.h"
#include "lib/mod/clock/catalog/clock_catalog.h"

enum { SOME_WORD = 0x5a5a5a00, TICKS = 2000, SOME_TURNS = 4, LOOKS_LEAST = 3 };

typedef struct seen_on_the_stack {
    uint32_t begins;
    uint32_t beside;
    uint32_t in_the_hold;
    size_t of_the_other;
    size_t of_its_own;
} seen_on_the_stack;

static const char TOO_DEEP[] = "the stack was used deeper than it is emptied";
static seen_on_the_stack seen;
static rootswap_port real;
static size_t painted;

static void look_at_the_stack(uint8_t who_works) {
    seen.of_its_own += stack_kit_left(SOME_WORD + who_works);
    seen.of_the_other += stack_kit_left(SOME_WORD + 1u - who_works);
}

static bool turn_begins(void *context) {
    if (painted > 0) {
        seen.begins++;
        look_at_the_stack(swap_kit_running());
        stack_kit_paint(SOME_WORD + swap_kit_running(), painted);
    }
    return fx_stopping(context);
}

static bool wants_back(void *context, const rootswap_sight *sight) {
    seen.beside++;
    if (rootswap_one.step < ROOTSWAP_OPENING) look_at_the_stack(swap_kit_running() == 0 ? 1 : 0);
    return real.wants_back(context, sight);
}

static bool settled(void *context, const rootswap_sight *sight, const rootswap_ended *how) {
    seen.in_the_hold++;
    look_at_the_stack(swap_kit_running());
    return real.settled(context, sight, how);
}

static bool grows(void) {
    const clock_tick tick = {.at_s = FX_WALL_SECONDS};
    const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
    for (uint32_t count = 0; count < TICKS; count++) {
        if (evhost_push(&rootswap_one.running.memory->host, &input) != EVHOST_OK || swap_kit_turns(1) != ROOT_GOING) return false;
    }
    return true;
}

static bool serves(size_t words) {
    root_fx_reset();
    painted = 0;
    fx_world.stopping = turn_begins;
    if (!swap_kit_starts() || !grows()) return false;
    memset(&seen, 0, sizeof seen);
    real = rootswap_one.port;
    rootswap_one.port.wants_back = wants_back;
    rootswap_one.port.settled = settled;
    painted = words;
    swap_kit.offered = true;
    return true;
}

static void check_what_was_seen(ctest_t *test) {
    CHECK(test, seen.begins >= LOOKS_LEAST);
    CHECK(test, seen.beside >= LOOKS_LEAST);
    CHECK(test, seen.in_the_hold > 0);
    CHECK_EQ_U64(test, seen.of_the_other, 0);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK(test, seen.of_its_own > 0 && seen.of_the_other == 0);
    CHECK_EQ_U64(test, fx_said_count(TOO_DEEP), 0);
}

static void t_the_next_one_finds_nothing_of_the_one_before_on_the_stack(ctest_t *test) {
    CHECK(test, serves(STACK_KIT_WORDS));
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
    check_what_was_seen(test);
}

static void t_the_one_before_finds_nothing_of_the_next_one_on_the_stack(ctest_t *test) {
    CHECK(test, serves(STACK_KIT_WORDS));
    swap_kit.settles_that_fail = 1;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    check_what_was_seen(test);
}

static void t_a_stack_used_deeper_than_it_is_emptied_is_told_once(ctest_t *test) {
    CHECK(test, serves(STACK_KIT_DEEP_WORDS));
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK_EQ_I64(test, swap_kit.end, ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, fx_said_count(TOO_DEEP), 1);
}

CTEST_SUITE("rootswap_stack",
            {"the_next_one_finds_nothing_of_the_one_before_on_the_stack", t_the_next_one_finds_nothing_of_the_one_before_on_the_stack},
            {"the_one_before_finds_nothing_of_the_next_one_on_the_stack", t_the_one_before_finds_nothing_of_the_next_one_on_the_stack},
            {"a_stack_used_deeper_than_it_is_emptied_is_told_once", t_a_stack_used_deeper_than_it_is_emptied_is_told_once})
