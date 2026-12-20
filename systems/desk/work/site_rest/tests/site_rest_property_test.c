#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

enum {
    SITE_REST_PROP_SITES = 6,
    SITE_REST_PROP_STEPS = 200
};

static site_rest_state site_rest_prop_saved;
static site_rest_item_info site_rest_prop_items[SITE_REST_MAX_ITEMS];

static uint64_t site_rest_prop_rng(uint64_t *state) {
    uint64_t value = *state;
    value ^= value << 13u;
    value ^= value >> 7u;
    value ^= value << 17u;
    *state = value;
    return value;
}

static bool site_rest_prop_items_ordered(const site_rest_state *state) {
    uint32_t count = site_rest_list_open(state, site_rest_prop_items, SITE_REST_MAX_ITEMS);
    if (count != site_rest_open_count(state)) return false;
    for (uint32_t index = 1; index < count; index++) {
        if (site_rest_prop_items[index].order_rank < site_rest_prop_items[index - 1u].order_rank) {
            return false;
        }
    }
    return true;
}

static bool site_rest_prop_decisions_hold(const site_rest_state *state, int64_t now_us) {
    for (uint8_t seed = 0u; seed < SITE_REST_PROP_SITES; seed++) {
        uint8_t key[WORK_HASH_BYTES];
        site_rest_site_info info;
        site_rest_decision decision;
        site_rest_bench_key(key, seed);
        decision = site_rest_may_start(state, key, now_us);
        if (!site_rest_get_site(state, key, now_us, &info)) continue;
        if (info.open_item_count > 0u && decision.allowed != 0u) return false;
        if (info.resting != 0u && decision.allowed != 0u) return false;
    }
    return true;
}

static void site_rest_prop_step(uint64_t *rng, uint32_t *next_run, int64_t *clock_s) {
    uint64_t roll = site_rest_prop_rng(rng);
    uint8_t action = (uint8_t)(roll % 5u);
    uint8_t seed = (uint8_t)((roll >> 8u) % SITE_REST_PROP_SITES);
    uint8_t reason = (uint8_t)((roll >> 16u) % (WORK_STOP_MAX + 1u));
    *clock_s += (int64_t)((roll >> 24u) % 7200u);
    if (action == 0u) {
        (void)site_rest_bench_run_started(*next_run, seed, site_rest_bench_time_us(*clock_s));
        *next_run += 1u;
    } else if (action == 1u) {
        uint32_t run_id = *next_run > 1u ? *next_run - 1u : 1u;
        uint8_t result = (uint8_t)(((roll >> 32u) % WORK_RESULT_MAX) + 1u);
        (void)site_rest_bench_run_ended_at(run_id, result, reason, site_rest_bench_time_us(*clock_s));
    } else if (action == 2u) {
        (void)site_rest_bench_clear(seed, 1u, reason, site_rest_bench_time_us(*clock_s));
    } else if (action == 3u) {
        uint32_t warn_s = 3600u + (uint32_t)((roll >> 36u) % 86400u);
        uint32_t other_s = (uint32_t)((roll >> 44u) % 3600u);
        uint32_t gap_s = (uint32_t)((roll >> 52u) % 3600u);
        (void)site_rest_bench_set_rest(warn_s, other_s, gap_s, site_rest_bench_time_us(*clock_s));
    } else {
        (void)site_rest_bench_tick(site_rest_bench_time_us(*clock_s));
    }
}

static void t_property_never_starts_blocked_or_resting(ctest_t *test) {
    uint64_t rng = 0x51A7E2E570001234ull;
    uint32_t next_run = 1u;
    int64_t clock_s = 0;
    CHECK(test, site_rest_bench_open());
    for (uint32_t step = 0u; step < SITE_REST_PROP_STEPS; step++) {
        site_rest_prop_step(&rng, &next_run, &clock_s);
        CHECK(test, site_rest_prop_decisions_hold(site_rest_bench_state(), site_rest_bench_time_us(clock_s)));
        CHECK(test, site_rest_prop_items_ordered(site_rest_bench_state()));
    }
    memcpy(&site_rest_prop_saved, site_rest_bench_state(), sizeof site_rest_prop_saved);
    CHECK_EQ_I64(test, evtest_kit_refold(site_rest_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &site_rest_prop_saved, sizeof site_rest_prop_saved,
                 site_rest_bench_state(), sizeof site_rest_prop_saved);
}

CTEST_SUITE("site_rest_property",
            {"property_never_starts_blocked_or_resting", t_property_never_starts_blocked_or_resting})
