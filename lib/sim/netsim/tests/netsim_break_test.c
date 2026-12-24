#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/netsim/tests/netkit.h"

enum { MANY = 50, LONG_MS = 100000, SEED = 11 };

static const netsim_link OPEN = {.least_ms = 10, .most_ms = 10};
static const netsim_link CUT = {.least_ms = 10, .most_ms = 10, .cut = true};
static const netsim_link STALLED = {.least_ms = 10, .most_ms = 10, .stalled = true};

static netkit kit;

static void open_pair(ctest_t *test, const netsim_link *link) {
    CHECK(test, netkit_open(&kit, SEED));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, link, 0));
    CHECK(test, netkit_link(&kit, (netsim_path){1, 0}, &OPEN, 0));
}

static void t_a_cut_is_one_way(ctest_t *test) {
    open_pair(test, &CUT);
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 1, 0));
    CHECK(test, netkit_send(&kit, (netsim_path){1, 0}, 2, 0));
    netkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, netkit_seen_on(&kit, (netsim_path){0, 1}), 0);
    CHECK_EQ_U64(test, netkit_seen_on(&kit, (netsim_path){1, 0}), 1);
    CHECK_EQ_U64(test, kit.net.counts.cut, 1);
    CHECK(test, netkit_balanced(&kit));
}

static void t_a_cut_loses_what_comes_due_while_it_lasts(ctest_t *test) {
    open_pair(test, &OPEN);
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 1, 0));
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 2, 5));
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 3, 9));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, &CUT, 12));
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 4, 14));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, &OPEN, 18));
    netkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, kit.seen_count, 2);
    CHECK_EQ_U64(test, kit.seen[0].number, 1);
    CHECK_EQ_U64(test, kit.seen[1].number, 3);
    CHECK_EQ_U64(test, kit.net.counts.cut, 2);
    CHECK(test, netkit_balanced(&kit));
}

static void t_a_cut_link_gives_its_places_back(ctest_t *test) {
    open_pair(test, &OPEN);
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 1, 0));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, &CUT, 5));
    CHECK_EQ_U64(test, netsim_next_ms(&kit.net), 10);
    CHECK(test, !netsim_take(&kit.net, 10, &kit.frame));
    CHECK_EQ_U64(test, netsim_next_ms(&kit.net), NETSIM_NEVER);
    CHECK_EQ_U64(test, kit.net.counts.cut, 1);
}

static void t_a_stalled_link_delivers_everything_after_the_stall(ctest_t *test) {
    open_pair(test, &STALLED);
    for (uint32_t number = 0; number < MANY; number++) {
        CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, number, number));
    }
    CHECK_EQ_U64(test, netsim_next_ms(&kit.net), NETSIM_NEVER);
    CHECK(test, !netsim_take(&kit.net, 500, &kit.frame));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, &OPEN, 500));
    netkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, netkit_seen_on(&kit, (netsim_path){0, 1}), MANY);
    CHECK_EQ_U64(test, kit.seen[0].number, 0);
    CHECK_EQ_U64(test, kit.seen[MANY - 1].number, MANY - 1);
    CHECK(test, netkit_balanced(&kit));
}

static void t_a_stall_holds_only_what_had_not_arrived(ctest_t *test) {
    open_pair(test, &OPEN);
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 1, 0));
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 2, 5));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, &STALLED, 12));
    netkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, kit.seen_count, 1);
    CHECK_EQ_U64(test, kit.seen[0].number, 1);
}

static void t_a_cut_after_a_stall_loses_the_held_frames(ctest_t *test) {
    open_pair(test, &STALLED);
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 1, 0));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, &CUT, 50));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, &OPEN, 60));
    netkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, kit.seen_count, 0);
    CHECK_EQ_U64(test, kit.net.counts.cut, 1);
}

CTEST_SUITE("netsim_break",
    {"a_cut_is_one_way", t_a_cut_is_one_way},
    {"a_cut_loses_what_comes_due_while_it_lasts", t_a_cut_loses_what_comes_due_while_it_lasts},
    {"a_cut_link_gives_its_places_back", t_a_cut_link_gives_its_places_back},
    {"a_stalled_link_delivers_everything_after_the_stall", t_a_stalled_link_delivers_everything_after_the_stall},
    {"a_stall_holds_only_what_had_not_arrived", t_a_stall_holds_only_what_had_not_arrived},
    {"a_cut_after_a_stall_loses_the_held_frames", t_a_cut_after_a_stall_loses_the_held_frames})
