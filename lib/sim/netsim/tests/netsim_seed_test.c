#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/netsim/tests/netkit.h"

enum { ROUNDS = 100, STEP_MS = 3, LONG_MS = 100000, SEEDS = 50 };

static const netsim_path FORTH = {0, 1};
static const netsim_path BACK = {1, 0};
static const netsim_path ASIDE = {0, 2};
static const netsim_link ROUGH = {.least_ms = 1, .most_ms = 40, .lost_ppm = 200000, .doubled_ppm = 200000};
static const netsim_link ORDERLY = {.most_ms = 5, .ordered = true};
static const netsim_link CUT = {.cut = true};

static netkit first;
static netkit second;

static bool send_round(netkit *kit, uint32_t round) {
    const uint64_t now_ms = (uint64_t)round * STEP_MS;
    netkit_run_to(kit, now_ms);
    return netkit_send(kit, FORTH, round, now_ms) && netkit_send(kit, BACK, round, now_ms) &&
           netkit_send(kit, ASIDE, round, now_ms);
}

static bool run(netkit *kit, uint64_t seed, const netsim_link *changed) {
    bool good = netkit_open(kit, seed) && netkit_link(kit, FORTH, &ROUGH, 0) && netkit_link(kit, BACK, &ROUGH, 0) &&
                netkit_link(kit, ASIDE, &ROUGH, 0);
    for (uint32_t round = 0; round < ROUNDS; round++) {
        if (round == ROUNDS / 2) {
            good = good && netkit_link(kit, FORTH, changed, (uint64_t)round * STEP_MS);
        }
        good = good && send_round(kit, round);
    }
    netkit_run_to(kit, LONG_MS);
    return good && netkit_balanced(kit);
}

static bool same_seen(const netkit *left, const netkit *right) {
    return left->seen_count == right->seen_count &&
           memcmp(left->seen, right->seen, left->seen_count * sizeof left->seen[0]) == 0;
}

static bool is_on(const netkit_seen *seen, netsim_path path) {
    return seen->path.from == path.from && seen->path.into == path.into;
}

static uint32_t next_on(const netkit *kit, uint32_t index, netsim_path path) {
    while (index < kit->seen_count && !is_on(&kit->seen[index], path)) {
        index++;
    }
    return index;
}

static bool same_way(netsim_path path) {
    uint32_t left = next_on(&first, 0, path);
    uint32_t right = next_on(&second, 0, path);
    while (left < first.seen_count && right < second.seen_count) {
        if (memcmp(&first.seen[left], &second.seen[right], sizeof first.seen[left]) != 0) {
            return false;
        }
        left = next_on(&first, left + 1u, path);
        right = next_on(&second, right + 1u, path);
    }
    return left == first.seen_count && right == second.seen_count;
}

static void check_others(ctest_t *test, const netsim_link *changed) {
    CHECK(test, run(&first, 3, &ROUGH));
    CHECK(test, run(&second, 3, changed));
    CHECK(test, netkit_seen_on(&first, BACK) > 0 && netkit_seen_on(&first, ASIDE) > 0);
    CHECK(test, !same_way(FORTH));
    CHECK(test, same_way(BACK));
    CHECK(test, same_way(ASIDE));
}

static void t_the_same_seed_gives_the_same_deliveries(ctest_t *test) {
    CHECK(test, run(&first, 3, &ROUGH));
    CHECK(test, run(&second, 3, &ROUGH));
    CHECK(test, first.seen_count > ROUNDS);
    CHECK(test, same_seen(&first, &second));
    CHECK(test, run(&second, 4, &ROUGH));
    CHECK(test, !same_seen(&first, &second));
}

static void t_a_changed_link_leaves_the_other_links_alone(ctest_t *test) {
    check_others(test, &ORDERLY);
    check_others(test, &CUT);
}

static void t_a_link_draws_the_same_number_whatever_its_settings(ctest_t *test) {
    CHECK(test, run(&first, 3, &ROUGH));
    CHECK(test, run(&second, 3, &CUT));
    CHECK_EQ_MEM(test, &first.net.ways[0][1].random, sizeof(simrng_t), &second.net.ways[0][1].random, sizeof(simrng_t));
    CHECK(test, run(&second, 3, &ORDERLY));
    CHECK_EQ_MEM(test, &first.net.ways[0][1].random, sizeof(simrng_t), &second.net.ways[0][1].random, sizeof(simrng_t));
}

static void t_two_directions_have_streams_of_their_own(ctest_t *test) {
    CHECK(test, netkit_open(&first, 3));
    CHECK(test, memcmp(&first.net.ways[0][1].random, &first.net.ways[1][0].random, sizeof(simrng_t)) != 0);
    CHECK(test, memcmp(&first.net.ways[0][1].random, &first.net.ways[0][2].random, sizeof(simrng_t)) != 0);
}

static void t_every_frame_is_counted_once_at_its_end(ctest_t *test) {
    for (uint64_t seed = 0; seed < SEEDS; seed++) {
        CHECK(test, run(&first, seed, &CUT));
        CHECK_EQ_U64(test, first.net.counts.sent, 3u * ROUNDS);
    }
}

CTEST_SUITE("netsim_seed",
    {"the_same_seed_gives_the_same_deliveries", t_the_same_seed_gives_the_same_deliveries},
    {"a_changed_link_leaves_the_other_links_alone", t_a_changed_link_leaves_the_other_links_alone},
    {"a_link_draws_the_same_number_whatever_its_settings", t_a_link_draws_the_same_number_whatever_its_settings},
    {"two_directions_have_streams_of_their_own", t_two_directions_have_streams_of_their_own},
    {"every_frame_is_counted_once_at_its_end", t_every_frame_is_counted_once_at_its_end})
