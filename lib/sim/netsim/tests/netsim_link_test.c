#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/netsim/tests/netkit.h"

enum { MANY = 200, LONG_MS = 100000, SEED = 7 };

static netkit kit;
static netkit other;

static void send_many(ctest_t *test, netkit *into_kit, const netsim_link *link) {
    CHECK(test, netkit_open(into_kit, SEED));
    CHECK(test, netkit_link(into_kit, (netsim_path){0, 1}, link, 0));
    for (uint32_t number = 0; number < MANY; number++) {
        CHECK(test, netkit_send(into_kit, (netsim_path){0, 1}, number, number));
    }
    netkit_run_to(into_kit, LONG_MS);
    CHECK(test, netkit_balanced(into_kit));
}

static uint32_t steps_back(const netkit *seen_kit) {
    uint32_t back = 0;
    for (uint32_t index = 1; index < seen_kit->seen_count; index++) {
        back += seen_kit->seen[index].number < seen_kit->seen[index - 1u].number ? 1u : 0u;
    }
    return back;
}

static bool all_within(const netkit *seen_kit, uint64_t least_ms, uint64_t most_ms) {
    for (uint32_t index = 0; index < seen_kit->seen_count; index++) {
        const uint64_t took_ms = seen_kit->seen[index].at_ms - seen_kit->seen[index].number;
        if (took_ms < least_ms || took_ms > most_ms) {
            return false;
        }
    }
    return true;
}

static void t_a_frame_arrives_whole_after_its_delay(ctest_t *test) {
    CHECK(test, netkit_open(&kit, SEED));
    CHECK(test, netkit_link(&kit, (netsim_path){2, 3}, &(netsim_link){.least_ms = 40, .most_ms = 40}, 0));
    CHECK_EQ_U64(test, netsim_next_ms(&kit.net), NETSIM_NEVER);
    CHECK(test, netkit_send(&kit, (netsim_path){2, 3}, NETKIT_BIG, 5));
    CHECK_EQ_U64(test, netsim_next_ms(&kit.net), 45);
    CHECK(test, !netsim_take(&kit.net, 44, &kit.frame));
    netkit_run_to(&kit, 45);
    CHECK_EQ_U64(test, netkit_seen_on(&kit, (netsim_path){2, 3}), 1);
    CHECK(test, netkit_balanced(&kit));
}

static void t_every_delay_lies_between_least_and_most(ctest_t *test) {
    send_many(test, &kit, &(netsim_link){.least_ms = 10, .most_ms = 13});
    CHECK_EQ_U64(test, kit.seen_count, MANY);
    CHECK(test, all_within(&kit, 10, 13));
    CHECK(test, !all_within(&kit, 11, 13));
    CHECK(test, !all_within(&kit, 10, 12));
}

static void t_a_doubled_frame_arrives_twice(ctest_t *test) {
    send_many(test, &kit, &(netsim_link){.most_ms = 20, .doubled_ppm = NETSIM_MILLION});
    CHECK_EQ_U64(test, kit.net.counts.sent, MANY);
    CHECK_EQ_U64(test, kit.net.counts.doubled, MANY);
    CHECK_EQ_U64(test, kit.net.counts.delivered, 2u * MANY);
    CHECK_EQ_U64(test, kit.seen_count, 2u * MANY);
}

static void t_a_lost_frame_never_arrives(ctest_t *test) {
    send_many(test, &kit, &(netsim_link){.lost_ppm = NETSIM_MILLION, .doubled_ppm = NETSIM_MILLION});
    CHECK_EQ_U64(test, kit.net.counts.sent, MANY);
    CHECK_EQ_U64(test, kit.net.counts.lost, MANY);
    CHECK_EQ_U64(test, kit.net.counts.doubled, 0);
    CHECK_EQ_U64(test, kit.seen_count, 0);
}

static void t_a_part_of_the_frames_is_lost_and_doubled(ctest_t *test) {
    send_many(test, &kit, &(netsim_link){.lost_ppm = NETSIM_MILLION / 2, .doubled_ppm = NETSIM_MILLION / 2});
    CHECK(test, kit.net.counts.lost > MANY / 4 && kit.net.counts.lost < 3 * MANY / 4);
    CHECK(test, kit.net.counts.doubled > MANY / 10 && kit.net.counts.doubled < MANY / 2);
}

static void t_an_ordered_link_never_reorders(ctest_t *test) {
    send_many(test, &kit, &(netsim_link){.least_ms = 1, .most_ms = 50, .doubled_ppm = 100000, .ordered = true});
    CHECK(test, kit.seen_count > MANY);
    CHECK_EQ_U64(test, steps_back(&kit), 0);
}

static void t_an_unordered_link_reorders(ctest_t *test) {
    send_many(test, &other, &(netsim_link){.least_ms = 1, .most_ms = 50, .doubled_ppm = 100000});
    CHECK(test, other.seen_count > MANY);
    CHECK(test, steps_back(&other) > 0);
}

static void t_the_frame_past_the_last_place_is_lost_and_counted(ctest_t *test) {
    CHECK(test, netkit_open(&kit, SEED));
    CHECK(test, netkit_link(&kit, (netsim_path){0, 1}, &(netsim_link){.least_ms = 10, .most_ms = 10}, 0));
    for (uint32_t number = 0; number < NETSIM_FRAMES; number++) {
        CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, number, 0));
    }
    CHECK_EQ_U64(test, kit.net.counts.no_room, 0);
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, NETSIM_FRAMES, 0));
    CHECK_EQ_U64(test, kit.net.counts.no_room, 1);
    netkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, kit.seen_count, NETSIM_FRAMES);
    CHECK_EQ_U64(test, kit.seen[NETSIM_FRAMES - 1].number, NETSIM_FRAMES - 1);
    CHECK(test, netkit_balanced(&kit));
    CHECK(test, netkit_send(&kit, (netsim_path){0, 1}, 1, LONG_MS));
    CHECK_EQ_U64(test, kit.net.counts.no_room, 1);
}

static void t_wrong_hosts_and_sizes_are_refused(ctest_t *test) {
    CHECK(test, netkit_open(&kit, SEED));
    CHECK(test, !netkit_send(&kit, (netsim_path){0, 4}, 1, 0));
    CHECK(test, !netkit_send(&kit, (netsim_path){4, 0}, 1, 0));
    CHECK(test, !netkit_send(&kit, (netsim_path){2, 2}, 1, 0));
    kit.frame = (netsim_frame){.path = {0, 1}, .len = NETSIM_FRAME_BYTES + 1};
    CHECK_EQ_I64(test, netsim_send(&kit.net, &kit.frame, 0), NETSIM_E_SIZE);
    CHECK_EQ_U64(test, kit.net.counts.sent, 0);
}

static void t_wrong_links_are_refused(ctest_t *test) {
    CHECK(test, netkit_open(&kit, SEED));
    CHECK(test, !netkit_link(&kit, (netsim_path){0, 4}, &(netsim_link){0}, 0));
    CHECK(test, !netkit_link(&kit, (netsim_path){0, 1}, &(netsim_link){.least_ms = 2, .most_ms = 1}, 0));
    CHECK(test, !netkit_link(&kit, (netsim_path){0, 1}, &(netsim_link){.lost_ppm = NETSIM_MILLION + 1}, 0));
    CHECK(test, !netkit_link(&kit, (netsim_path){0, 1}, &(netsim_link){.doubled_ppm = NETSIM_MILLION + 1}, 0));
}

static void t_a_net_has_one_to_24_hosts(ctest_t *test) {
    CHECK(test, !netsim_init(&other.net, 0, &(simrng_t){{1, 2, 3, 4}}));
    CHECK(test, !netsim_init(&other.net, NETSIM_HOSTS + 1, &(simrng_t){{1, 2, 3, 4}}));
    CHECK(test, netsim_init(&other.net, NETSIM_HOSTS, &(simrng_t){{1, 2, 3, 4}}));
}

CTEST_SUITE("netsim_link",
    {"a_frame_arrives_whole_after_its_delay", t_a_frame_arrives_whole_after_its_delay},
    {"every_delay_lies_between_least_and_most", t_every_delay_lies_between_least_and_most},
    {"a_doubled_frame_arrives_twice", t_a_doubled_frame_arrives_twice},
    {"a_lost_frame_never_arrives", t_a_lost_frame_never_arrives},
    {"a_part_of_the_frames_is_lost_and_doubled", t_a_part_of_the_frames_is_lost_and_doubled},
    {"an_ordered_link_never_reorders", t_an_ordered_link_never_reorders},
    {"an_unordered_link_reorders", t_an_unordered_link_reorders},
    {"the_frame_past_the_last_place_is_lost_and_counted", t_the_frame_past_the_last_place_is_lost_and_counted},
    {"wrong_hosts_and_sizes_are_refused", t_wrong_hosts_and_sizes_are_refused},
    {"wrong_links_are_refused", t_wrong_links_are_refused},
    {"a_net_has_one_to_24_hosts", t_a_net_has_one_to_24_hosts})
