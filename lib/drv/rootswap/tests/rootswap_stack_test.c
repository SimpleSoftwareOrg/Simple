#define _GNU_SOURCE
#include <string.h>
#include <ucontext.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"
#include "lib/io/posix_own/posix_own.h"
#include "lib/mod/clock/catalog/clock_catalog.h"

enum { APPLICATIONS = 2, FILE_BYTES = 4096, FROM_HERE = 256, TICKS = 2000, SOME_TURNS = 4, MANY_LOOKS = 5 };
enum { PAINTED_WORDS = (POWN_WIPED_BYTES - 16384) / sizeof(uintptr_t) };

typedef struct seen_on_the_stack {
    uint64_t looks;
    uint64_t of_the_other;
    uint64_t of_its_own;
} seen_on_the_stack;

static unsigned char files[APPLICATIONS][FILE_BYTES];
static seen_on_the_stack seen;
static ucontext_t place;
static bool paints;
static ports_kfs_t real_data;
static ports_kfs_ops_t watched;

static volatile uintptr_t *below(void) {
    volatile uintptr_t *words = NULL;
    uintptr_t lowest = 0;
    if (getcontext(&place) != 0) return NULL;
    lowest = (uintptr_t)place.uc_mcontext.gregs[REG_RSP] - FROM_HERE - PAINTED_WORDS * sizeof lowest;
    memcpy(&words, &lowest, sizeof lowest);
    return words;
}

__attribute__((noinline)) static void paint(uint8_t which) {
    volatile uintptr_t *words = below();
    for (size_t index = 0; words != NULL && index < PAINTED_WORDS; index++) words[index] = pown_address(&files[which][index % FILE_BYTES]);
}

__attribute__((noinline)) static void look_at_the_stack(uint8_t who_works) {
    const volatile uintptr_t *words = below();
    seen.looks++;
    for (size_t index = 0; words != NULL && index < PAINTED_WORDS; index++) {
        const uintptr_t word = words[index];
        if (pown_holds(files[who_works], FILE_BYTES, word)) seen.of_its_own++;
        if (pown_holds(files[1u - who_works], FILE_BYTES, word)) seen.of_the_other++;
    }
}

static bool turn_begins(void *context) {
    look_at_the_stack(swap_kit_running());
    if (paints) paint(swap_kit_running());
    return fx_stopping(context);
}

static ports_kfs_err_t read_beside(void *context, core_str_t name, uint64_t offset, void *into, size_t capacity, size_t *got) {
    const bool is_beside = rootswap_one.step == ROOTSWAP_FOLDING || rootswap_one.step == ROOTSWAP_DRAINING;
    look_at_the_stack(is_beside ? 1u - swap_kit_running() : swap_kit_running());
    return real_data.ops->read_at(context, name, offset, into, capacity, got);
}

static bool (*open_really)(void *context, uint8_t place_wanted, const char *path, ports_kfs_t *found);

static bool open_watched(void *context, uint8_t place_wanted, const char *path, ports_kfs_t *found) {
    if (!open_really(context, place_wanted, path, found)) return false;
    if (place_wanted != ROOT_PLACE_DATA) return true;
    real_data = *found;
    watched = *found->ops;
    watched.read_at = read_beside;
    found->ops = &watched;
    return true;
}

static bool grows(void) {
    const clock_tick tick = {.at_s = FX_WALL_SECONDS};
    const evhost_input input = {.system = FX_FRONT, .kind = FX_TICK, .len = sizeof tick, .payload = &tick};
    for (uint32_t count = 0; count < TICKS; count++) {
        if (evhost_push(&rootswap_one.running.memory->host, &input) != EVHOST_OK || swap_kit_turns(1) != ROOT_GOING) return false;
    }
    return true;
}

static bool serves(void) {
    root_fx_reset();
    memset(&seen, 0, sizeof seen);
    paints = false;
    open_really = fx_world.open;
    fx_world.open = open_watched;
    fx_world.stopping = turn_begins;
    if (!swap_kit_starts() || !grows() || swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    memset(&seen, 0, sizeof seen);
    paints = true;
    swap_kit.offered = true;
    return true;
}

static void t_the_next_one_finds_nothing_of_the_one_before_on_the_stack(ctest_t *test) {
    CHECK(test, serves());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
    CHECK(test, seen.looks > MANY_LOOKS);
    CHECK_EQ_U64(test, seen.of_the_other, 0);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK(test, seen.of_its_own > 0 && seen.of_the_other == 0);
}

static void t_the_one_before_finds_nothing_of_a_refused_one_on_the_stack(ctest_t *test) {
    CHECK(test, serves());
    swap_kit.settles_that_fail = 1;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    CHECK(test, seen.looks > MANY_LOOKS);
    CHECK_EQ_U64(test, seen.of_the_other, 0);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK(test, seen.of_its_own > 0 && seen.of_the_other == 0);
}

CTEST_SUITE("rootswap_stack",
            {"the_next_one_finds_nothing_of_the_one_before_on_the_stack", t_the_next_one_finds_nothing_of_the_one_before_on_the_stack},
            {"the_one_before_finds_nothing_of_a_refused_one_on_the_stack", t_the_one_before_finds_nothing_of_a_refused_one_on_the_stack})
