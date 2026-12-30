#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEEDS = 120, MOVES = 24, DEATH_WITHIN = 40, DELIVER_MOST = 4, EMIT_MOST = 3, FAMILIES = 2, BUILDS = 5, KINDS_OF_MOVE = 8 };

typedef struct build {
    const ev_application *application;
    bool third;
} build;

static const build g_builds[FAMILIES][BUILDS] = {
    {{&evlink_pair_application, false},
     {&pair_marked_application, false},
     {&pair_mark_backfill_application, false},
     {&pair_both_backfill_application, false},
     {&evlink_trio_backfill_application, true}},
    {{&evlink_pair_application, false},
     {&trio_application, true},
     {&trio_less_application, true},
     {&trio_moved_application, true},
     {&trio_alone_application, true}},
};

static kit_host g_host;
static kit_host g_replay;
static simrng_t g_random;
static const build *g_family;
static const build *g_now;
static uint32_t g_replayed;
static uint32_t g_opens;
static uint32_t g_refused;
static uint32_t g_deaths;

static uint32_t pick(uint32_t count) {
    return (uint32_t)simrng_below(&g_random, count);
}

static bool opens(const build *wanted) {
    evlink_rc result = evlink_kit_open(&g_host, kit_plan(0, wanted->application));
    if (result == EVLINK_OK) {
        g_now = wanted;
        g_opens++;
        return true;
    }
    if (result == EVLINK_MISMATCH || result == EVLINK_CORRUPT) return false;
    g_refused++;
    return result != EVLINK_IO;
}

static bool open_any(void) {
    const build *before = g_now;
    if (!opens(&g_family[pick(BUILDS)])) return false;
    return g_now != before || opens(before);
}

static rawfile_rc emit_any(void) {
    uint32_t count = 1u + pick(EMIT_MOST);
    uint32_t sort = pick(g_now->third ? 4 : 3);
    if (sort == 0) return kit_emit(&g_host, ALPHA, ALPHA_NOTE, count);
    if (sort == 1) return kit_emit(&g_host, ALPHA, ALPHA_MARK, count);
    if (sort == 2) return kit_refuse(&g_host, BETA, ALPHA + 1u);
    return kit_emit(&g_host, GAMMA, GAMMA_NOTE, count);
}

static bool move(void) {
    uint32_t sort = pick(KINDS_OF_MOVE);
    uint16_t target = (uint16_t)pick(g_now->third ? 3 : 2);
    if (sort == 0) return open_any();
    if (sort == 1) return opens(g_now);
    if (sort < 4) return kit_deliver(&g_host, target, 1u + pick(DELIVER_MOST)) == RAWFILE_OK;
    return emit_any() == RAWFILE_OK;
}

static bool die_and_come_back(void) {
    simfs_fault_t die = {SIMFS_FAULT_DIE, simfs_steps(link_kit_fs()) + 1u + pick(DEATH_WITHIN)};
    bool alive = true;
    if (!simfs_fault(link_kit_fs(), &die)) return false;
    for (uint32_t moves = 0; moves < DEATH_WITHIN && alive; moves++) alive = move();
    g_deaths += !alive;
    if (!simfs_revive(link_kit_fs())) return false;
    return opens(g_now);
}

static bool nothing_waits(evlink *links) {
    for (uint16_t target = 0; target < (g_now->third ? 3 : 2); target++) {
        if (evlink_pending(links, target) != 0) return false;
    }
    return true;
}

static bool everything_was_delivered_once(void) {
    evlink_rc replayed;
    if (!opens(g_now) || evlink_kit_drain(&g_host) != RAWFILE_OK || !opens(g_now)) return false;
    if (!nothing_waits(&g_host.links)) return false;
    replayed = link_kit_replay(&g_replay, kit_plan(1, g_now->application));
    if (replayed == EVLINK_SYSTEMS) return !g_now->third;
    g_replayed++;
    return replayed == EVLINK_OK && nothing_waits(&g_replay.links);
}

static bool play(uint32_t seed) {
    simrng_seed(&g_random, seed);
    g_family = g_builds[seed % FAMILIES];
    if (!link_kit_start() || !opens(&g_family[0])) return false;
    for (uint32_t turn = 0; turn < MOVES; turn++) {
        if (!move()) return false;
    }
    return die_and_come_back() && everything_was_delivered_once();
}

static void t_a_noted_search_finds_what_a_full_one_finds(ctest_t *test) {
    for (uint32_t seed = 1; seed <= SEEDS; seed++) {
        if (!play(seed)) CHECK_EQ_U64(test, seed, 0);
    }
    CHECK(test, g_opens > SEEDS * 4u && g_replayed > SEEDS / 2u);
    CHECK(test, g_refused > SEEDS / 8u && g_deaths > SEEDS / 2u);
}

CTEST_SUITE("evlink_note_play", {"a_noted_search_finds_what_a_full_one_finds", t_a_noted_search_finds_what_a_full_one_finds})
